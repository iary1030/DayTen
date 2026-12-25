#!/usr/bin/env bash
# DayTen compliance audit gate.
# Blocks CI with a non-zero exit code on: real place names, landmarks, military
# sites, geographic coordinates, unapproved map providers, or usable API keys.
# Usage:
#   bash tests/ci/compliance_gate.sh             # scan the whole repository
#   bash tests/ci/compliance_gate.sh --self-test # run fixture expectations
# A single line may be waived with the inline marker DT-COMPLIANCE-EXEMPT;
# whole-file waivers live in compliance_allowlist.txt and must state a reason.
set -uo pipefail

CI_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$CI_DIR/../.." && pwd)"

FORBIDDEN_TERMS="$CI_DIR/forbidden_terms.txt"
FORBIDDEN_DOMAINS="$CI_DIR/forbidden_map_domains.txt"
ALLOWED_DOMAINS="$CI_DIR/allowed_map_domains.txt"
ALLOWLIST="$CI_DIR/compliance_allowlist.txt"
FIXTURES="$CI_DIR/fixtures"

INLINE_EXEMPT="DT-COMPLIANCE-EXEMPT"

TMP_DIR="$(mktemp -d /tmp/dayten-compliance.XXXXXX)"
FINDINGS="$TMP_DIR/findings.txt"
: > "$FINDINGS"
cleanup() {
	rm -f "$FINDINGS" "$TMP_DIR/terms.clean" "$TMP_DIR/deny.clean" \
		"$TMP_DIR/allow.clean" "$TMP_DIR/allowlist.clean"
	rmdir "$TMP_DIR" 2>/dev/null || true
}
trap cleanup EXIT

clean_lines() {
	awk -F '#' '{ value=$1; gsub(/^[ \t]+|[ \t]+$/, "", value); if (value != "") print value }' "$1"
}

clean_lines "$FORBIDDEN_TERMS" > "$TMP_DIR/terms.clean"
clean_lines "$FORBIDDEN_DOMAINS" > "$TMP_DIR/deny.clean"
clean_lines "$ALLOWED_DOMAINS" > "$TMP_DIR/allow.clean"
clean_lines "$ALLOWLIST" > "$TMP_DIR/allowlist.clean"

record_finding() {
	printf '%s|%s|%s\n' "$1" "$2" "$3" >> "$FINDINGS"
}

snippet() {
	local text="$1"
	printf '%s' "${text:0:140}"
}

scan_file() {
	local abs="$1"
	[[ -f "$abs" ]] || return 0
	local rel="${abs#$REPO_ROOT/}"

	if grep -Fqx -- "$rel" "$TMP_DIR/allowlist.clean"; then
		return 0
	fi

	local line_no line lower hit host hosts allowed

	# 1) Forbidden real-world terms and restricted-area references.
	while IFS=: read -r line_no line; do
		[[ -n "$line_no" ]] || continue
		case "$line" in *"$INLINE_EXEMPT"*) continue ;; esac
		record_finding "$rel:$line_no" "forbidden-term" "$(snippet "$line")"
	done < <(grep -nF -f "$TMP_DIR/terms.clean" -- "$abs" 2>/dev/null || true)

	# 2) Decimal-degree coordinate pairs (no real coordinates may be stored).
	while IFS=: read -r line_no line; do
		[[ -n "$line_no" ]] || continue
		case "$line" in *"$INLINE_EXEMPT"*) continue ;; esac
		record_finding "$rel:$line_no" "real-coordinates" "$(snippet "$line")"
	done < <(grep -nE '[[:digit:]]{1,2}\.[[:digit:]]{3,}[[:space:]]*[,，][[:space:]]*[[:digit:]]{2,3}\.[[:digit:]]{3,}' -- "$abs" 2>/dev/null || true)

	# 3) Map providers: explicit deny list, plus any unapproved map-like host.
	while IFS=: read -r line_no line; do
		[[ -n "$line_no" ]] || continue
		case "$line" in *"$INLINE_EXEMPT"*) continue ;; esac
		lower="${line,,}"

		hit=""
		while IFS= read -r token; do
			[[ -n "$token" ]] || continue
			if [[ "$lower" == *"$token"* ]]; then
				hit="$token"
				break
			fi
		done < "$TMP_DIR/deny.clean"

		if [[ -n "$hit" ]]; then
			record_finding "$rel:$line_no" "forbidden-map-domain" "$(snippet "$line")"
			continue
		fi

		hosts="$(printf '%s\n' "$line" | grep -oE '[A-Za-z0-9._-]+\.[A-Za-z]{2,}' || true)"
		while IFS= read -r host; do
			[[ -n "$host" ]] || continue
			host="${host,,}"
			# Only real domains matter. Source filenames such as
			# "and-map-compliance.md" are not hosts, even though they contain
			# the substring "map" and a dot.
			case "$host" in
				*.com|*.org|*.net|*.cn|*.gov|*.io|*.me|*.dev|*.app|*.cc|*.tv|*.info|*.biz|*.edu) ;;
				*) continue ;;
			esac
			if [[ "$host" != *map* && "$host" != *geo* && "$host" != *osm* ]]; then
				continue
			fi
			allowed=0
			while IFS= read -r token; do
				[[ -n "$token" ]] || continue
				if [[ "$host" == *"$token"* ]]; then
					allowed=1
					break
				fi
			done < "$TMP_DIR/allow.clean"
			if [[ "$allowed" -eq 0 ]]; then
				record_finding "$rel:$line_no" "unapproved-map-domain" "$host"
			fi
		done <<< "$hosts"
	done < <(grep -nEi 'https?://|[[:alnum:].-]+\.(com|org|net|cn)|地图|map' -- "$abs" 2>/dev/null || true)

	# 4) Usable API keys. Placeholders such as YOUR_API_KEY do not match.
	while IFS=: read -r line_no line; do
		[[ -n "$line_no" ]] || continue
		case "$line" in *"$INLINE_EXEMPT"*) continue ;; esac
		record_finding "$rel:$line_no" "api-key" "$(snippet "$line")"
	done < <(grep -nE 'AIza[A-Za-z0-9_-]{20,}|sk-[A-Za-z0-9]{20,}|(api[_-]?key|apikey|token|secret)[[:space:]]*[:=][[:space:]]*[^[:space:]]{16,}' -- "$abs" 2>/dev/null || true)
}

collect_targets() {
	local root="$1"
	if [[ -d "$root" ]]; then
		find "$root" -type f \
			! -path '*/.git/*' \
			! -path '*/.workbuddy/*' \
			! -path '*/Intermediate/*' \
			! -path '*/Binaries/*' \
			! -path '*/Saved/*' \
			! -path '*/node_modules/*' \
			! -path '*/tests/ci/fixtures/*' \
			! -name '*.uasset' ! -name '*.umap' \
			! -name '*.dll' ! -name '*.exe' \
			! -name '*.png' ! -name '*.jpg' ! -name '*.jpeg' \
			! -name '*.gif' ! -name '*.pdf' ! -name '*.zip' \
			-print0
	else
		printf '%s\0' "$root"
	fi
}

run_scan() {
	local root="$1"
	: > "$FINDINGS"
	local file
	while IFS= read -r -d '' file; do
		scan_file "$file"
	done < <(collect_targets "$root")
	local count
	count="$(grep -c . "$FINDINGS" 2>/dev/null || true)"
	printf '%s' "${count:-0}"
}

print_findings() {
	while IFS='|' read -r where kind detail; do
		[[ -n "$where" ]] || continue
		printf '[FAIL] %-22s %s  %s\n' "$kind" "$where" "$detail"
	done < "$FINDINGS"
}

run_self_test() {
	local pass_count=0 fail_count=0
	local cases=(
		"positive_cloudlake.txt|pass"
		"negative_kunming.txt|fail"
		"negative_dianchi.txt|fail"
		"negative_coordinates.txt|fail"
		"negative_googlemaps.txt|fail"
		"negative_api_key.txt|fail"
	)
	local entry fixture expected count
	for entry in "${cases[@]}"; do
		fixture="${entry%%|*}"
		expected="${entry##*|}"
		count="$(run_scan "$FIXTURES/$fixture")"
		if [[ "$expected" == "pass" && "$count" -eq 0 ]]; then
			printf '[SELFTEST PASS] %s (clean)\n' "$fixture"
			pass_count=$((pass_count + 1))
		elif [[ "$expected" == "fail" && "$count" -gt 0 ]]; then
			printf '[SELFTEST PASS] %s (correctly blocked: %s finding(s))\n' "$fixture" "$count"
			pass_count=$((pass_count + 1))
		else
			printf '[SELFTEST FAIL] %s expected=%s findings=%s\n' "$fixture" "$expected" "$count"
			print_findings
			fail_count=$((fail_count + 1))
		fi
	done
	printf 'SELFTEST: %d passed, %d failed\n' "$pass_count" "$fail_count"
	[[ "$fail_count" -eq 0 ]] && exit 0 || exit 1
}

if [[ "${1:-scan}" == "--self-test" ]]; then
	run_self_test
fi

count="$(run_scan "$REPO_ROOT")"
if [[ "$count" -gt 0 ]]; then
	print_findings
	printf 'COMPLIANCE GATE: FAIL (%s finding(s))\n' "$count"
	exit 1
fi

printf 'COMPLIANCE GATE: PASS\n'
exit 0
