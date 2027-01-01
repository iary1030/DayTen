#!/usr/bin/env bash
# DayTen four-knob single-source check (ADR-005 / 03 GDD).
# Scope is deliberately narrowed to avoid false positives on non-knob engineering
# constants (clock ticks, memory half-life, social utility weights, comedy ability
# magnitudes) and on Tests/ expected-value literals:
#   Rule 1 (all .h/.cpp under Source/DayTen except FNDDataConfigTypes.h/.cpp):
#     forbid duplicated knob constant declarations (constexpr / const / #define).
#   Rule 2 (Core/ .h/.cpp code lines only, comments stripped):
#     forbid literal copies of the four frozen knob formulas:
#       devour exponent/decay, horde scale c/min, strength exponent b, saturation 1e9.
# Usage:
#   bash tests/ci/knob_single_source_check.sh
#   bash tests/ci/knob_single_source_check.sh --self-test
set -uo pipefail

CI_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$CI_DIR/../.." && pwd)"
SOURCE_ROOT="$REPO_ROOT/game/DayTen/Source/DayTen"
AUTHORITY_H="FND/DataConfig/FNDDataConfigTypes.h"
AUTHORITY_CPP="FND/DataConfig/FNDDataConfigTypes.cpp"

KNOB_NAMES=(
	StrengthAttr0 StrengthA StrengthB
	RegionBaseCap RegionBonusPerTier
	HordeBaseSize HordeScaleC HordeRefLevel HordeMinScale
	DevourBase DevourMultiplier DevourDecay
	SaturationLimit MathGuardMaxExponent
)
KNOB_ALT="$(IFS='|'; printf '%s' "${KNOB_NAMES[*]}")"
KNOB_DECL_RE="(^|[[:space:]])(#define[[:space:]]+|((static[[:space:]]+)?(constexpr|const)[[:space:]]+[A-Za-z0-9_:<>]+[[:space:]]+))(${KNOB_ALT})([[:space:];=,)]|$)"

# POSIX ERE only (no Python, no PCRE). Each entry is 'regex|label'.
FORMULA_PATTERNS=(
	'FMath::Pow\([[:space:]]*(2\.0|10\.0)[[:space:]]*,[^)]*(Level|SafeLevel|Exponent|n[^A-Za-z0-9_])|devour-exponent-literal'
	'FMath::Pow\([[:space:]]*0\.5[[:space:]]*,|devour-decay-literal'
	'\*[[:space:]]*0\.08([^0-9]|$)|horde-scale-c-literal'
	'FMath::Clamp\([^;]*0\.3[[:space:]]*,[[:space:]]*1\.0\)|horde-min-scale-literal'
	'FMath::Pow\([^,]+,[[:space:]]*0\.8[[:space:]]*\)|strength-b-literal'
	'(^|[^A-Za-z0-9_])1e9([^A-Za-z0-9_]|$)|saturation-limit-literal'
)

TMP_DIR="$(mktemp -d /tmp/dayten-knob.XXXXXX)"
FINDINGS="$TMP_DIR/findings.txt"
CLEANED="$TMP_DIR/cleaned.txt"
FINDING_COUNT=0
SCAN_ROOT="$SOURCE_ROOT"
: > "$FINDINGS"

cleanup() {
	rm -rf "$TMP_DIR"
}
trap cleanup EXIT

record_finding() {
	printf '%s|%s|%s\n' "$1" "$2" "$3" >> "$FINDINGS"
	FINDING_COUNT=$((FINDING_COUNT + 1))
}

snippet() {
	printf '%s' "${1:0:140}"
}

# Remove // line comments and /* ... */ block comments while preserving line numbers.
strip_comments() {
	awk '
	BEGIN { inblock = 0 }
	{
		line = $0
		out = ""
		i = 1
		n = length(line)
		while (i <= n) {
			if (inblock) {
				if (substr(line, i, 2) == "*/") { inblock = 0; i += 2 } else { i++ }
			} else if (substr(line, i, 2) == "/*") {
				inblock = 1; i += 2
			} else if (substr(line, i, 2) == "//") {
				break
			} else {
				out = out substr(line, i, 1)
				i++
			}
		}
		print out
	}
	' "$1"
}

scan_file() {
	local abs="$1"
	local rel="${abs#$SCAN_ROOT/}"
	[[ "$rel" == "$AUTHORITY_H" || "$rel" == "$AUTHORITY_CPP" ]] && return 0

	strip_comments "$abs" > "$CLEANED"

	local line_no line
	while IFS=: read -r line_no line; do
		[[ -n "$line_no" ]] || continue
		record_finding "$rel:$line_no" "duplicated-knob-constant" "$(snippet "$line")"
	done < <(grep -nE -- "$KNOB_DECL_RE" "$CLEANED" || true)

	if [[ "$rel" == Core/* ]]; then
		local entry pat label
		for entry in "${FORMULA_PATTERNS[@]}"; do
			pat="${entry%|*}"
			label="${entry##*|}"
			while IFS=: read -r line_no line; do
				[[ -n "$line_no" ]] || continue
				record_finding "$rel:$line_no" "$label" "$(snippet "$line")"
			done < <(grep -nE -- "$pat" "$CLEANED" || true)
		done
	fi
}

scan_tree() {
	local root="$1"
	SCAN_ROOT="$root"
	local file
	while IFS= read -r -d '' file; do
		scan_file "$file"
	done < <(find "$root" -type f \( -name '*.h' -o -name '*.cpp' \) -print0 | sort -z)
}

self_test() {
	local fx="$TMP_DIR/selftest"
	mkdir -p "$fx/Core"

	cat > "$fx/Core/CleanFixture.cpp" <<'EOF'
#include "FNDDataConfigTypes.h"
// Design formula: F(n) = 10.0 * 2.0^(n-1), saturation 1e9 belongs to FDayTenTuning.
double CleanSample(double ElapsedDays, const FDayTenTuning& Tuning)
{
	const double HalfLife = FMath::Pow(2.0, -ElapsedDays / Tuning.NpcMemoryHalfLifeDays);
	return Tuning.StrengthA * HalfLife + FDayTenMath::DevourRequiredUnits(3, Tuning);
}
EOF

	cat > "$fx/Core/DuplicateConstant.cpp" <<'EOF'
#include "FNDDataConfigTypes.h"
static constexpr double StrengthA = 0.15;
#define DevourDecay 0.5
EOF

	cat > "$fx/Core/FormulaLiteral.cpp" <<'EOF'
#include "FNDDataConfigTypes.h"
double BadFormula(int32 Level, const FDayTenTuning& Tuning)
{
	return FMath::Pow(2.0, Level - 1) * 10.0 + FMath::Pow(0.5, Level) + 1e9;
}
EOF

	local passed=0 failed=0
	local name expected
	for pair in "CleanFixture.cpp:0" "DuplicateConstant.cpp:2" "FormulaLiteral.cpp:3"; do
		name="${pair%%:*}"
		expected="${pair##*:}"
		: > "$FINDINGS"
		FINDING_COUNT=0
		SCAN_ROOT="$fx"
		scan_file "$fx/Core/$name"
		local actual="$FINDING_COUNT"
		local only_this
		only_this="$(grep -c "^Core/${name}:" "$FINDINGS" || true)"
		if [[ "$actual" -eq "$expected" && "$only_this" -eq "$expected" ]]; then
			printf 'SELFTEST PASS: %s (expected %d findings)\n' "$name" "$expected"
			passed=$((passed + 1))
		else
			printf 'SELFTEST FAIL: %s (expected %d, got %d; fixture hits %s)\n' \
				"$name" "$expected" "$actual" "$only_this"
			cat "$FINDINGS"
			failed=$((failed + 1))
		fi
	done

	printf 'KNOB SOURCE SELF-TEST: %d passed, %d failed\n' "$passed" "$failed"
	[[ "$failed" -eq 0 ]]
}

main() {
	if [[ "${1:-}" == "--self-test" ]]; then
		self_test
		exit $?
	fi

	: > "$FINDINGS"
	FINDING_COUNT=0
	scan_tree "$SOURCE_ROOT"
	if [[ "$FINDING_COUNT" -eq 0 ]]; then
		printf 'KNOB SOURCE CHECK: PASS\n'
		exit 0
	fi
	printf 'KNOB SOURCE CHECK: FAIL (%d findings)\n' "$FINDING_COUNT"
	cat "$FINDINGS"
	exit 1
}

main "$@"
