#include "FNDTelemetryLogic.h"

namespace
{
	void AddSample(FKnobSaturationReport& Report, FName Knob, int32 Level,
		double RawValue, double ClampedValue)
	{
		FKnobSaturationSample Sample;
		Sample.Knob = Knob;
		Sample.Level = Level;
		Sample.RawValue = RawValue;
		Sample.ClampedValue = ClampedValue;
		Sample.bFinite = FMath::IsFinite(RawValue) && FMath::IsFinite(ClampedValue);
		Sample.bClamped = !Sample.bFinite || FMath::Abs(RawValue - ClampedValue) > 1e-9;

		Report.Samples.Add(Sample);
		if (Sample.bClamped)
		{
			++Report.ClampCount;
		}
		if (!Sample.bFinite)
		{
			++Report.NonFiniteCount;
		}
		Report.MaxObservedValue = FMath::Max(Report.MaxObservedValue, Sample.ClampedValue);
	}

	void CheckMonotonic(FKnobSaturationReport& Report, int32 StartIndex, bool bNonDecreasing)
	{
		for (int32 i = StartIndex + 1; i < Report.Samples.Num(); ++i)
		{
			const double Prev = Report.Samples[i - 1].ClampedValue;
			const double Cur = Report.Samples[i].ClampedValue;
			const double Tol = 1e-9 * FMath::Max(1.0, FMath::Abs(Prev));
			const bool bViolation = bNonDecreasing ? (Cur + Tol < Prev) : (Cur - Tol > Prev);
			if (bViolation)
			{
				++Report.MonotonicityViolations;
			}
		}
	}
}

FKnobSaturationReport FNDTelemetryLogic::EvaluateFourKnobs(const FDayTenTuning& Tuning)
{
	FKnobSaturationReport Report;

	// Knob 1: strength curve attr(n) = attr0 * (1 + a * n^b), n = 0..1000.
	// n = 1000000 is the large-level saturation guard probe. With frozen tuning
	// (b=0.8), raw(1e6) ~= 9465.36 < SaturationLimit=1e9, so this probe verifies
	// finiteness and the upper bound rather than triggering a clamp; actual
	// engine-float clamping is exercised by the devour/horde/guard samples below.
	{
		const FName Knob(TEXT("StrengthCurve"));
		const int32 Start = Report.Samples.Num();
		for (int32 N = 0; N <= 1000; ++N)
		{
			const double Raw = Tuning.StrengthAttr0 *
				(1.0 + Tuning.StrengthA * FMath::Pow(static_cast<double>(N), Tuning.StrengthB));
			const double Clamped = FDayTenMath::SaturateForEngineFloat(Raw, Tuning);
			AddSample(Report, Knob, N, Raw, Clamped);
		}
		const int32 StressLevel = 1000000;
		const double RawStress = Tuning.StrengthAttr0 *
			(1.0 + Tuning.StrengthA * FMath::Pow(static_cast<double>(StressLevel), Tuning.StrengthB));
		AddSample(Report, Knob, StressLevel, RawStress,
			FDayTenMath::SaturateForEngineFloat(RawStress, Tuning));
		CheckMonotonic(Report, Start, true);
	}

	// Knob 4: devour threshold F(n) = base * multiplier^(n-1), n = 0..60,
	// plus MathGuardMaxExponent boundary probes above the guard.
	{
		const FName Knob(TEXT("DevourThreshold"));
		const int32 Start = Report.Samples.Num();
		const int32 Guard = FMath::Max(1, Tuning.MathGuardMaxExponent);
		for (int32 N = 0; N <= Guard + 2; ++N)
		{
			const double Raw = N <= 0 ? 0.0 :
				Tuning.DevourBase * FMath::Pow(Tuning.DevourMultiplier, static_cast<double>(N - 1));
			const double EngineValue = FDayTenMath::DevourRequiredUnits(N, Tuning);
			const double Clamped = FDayTenMath::SaturateForEngineFloat(EngineValue, Tuning);
			AddSample(Report, Knob, N, Raw, Clamped);
		}
		CheckMonotonic(Report, Start, true);
	}

	// Knob 3: horde scale = clamp(1 - c * max(0, maxLevel - L_ref), min, 1).
	{
		const FName Knob(TEXT("HordeScale"));
		const int32 Start = Report.Samples.Num();
		for (int32 MaxLevel = 0; MaxLevel <= 100; ++MaxLevel)
		{
			const double Raw = 1.0 - Tuning.HordeScaleC *
				static_cast<double>(FMath::Max(0, MaxLevel - Tuning.HordeRefLevel));
			const double Clamped = FDayTenMath::HordeScaleFactor(MaxLevel, Tuning);
			AddSample(Report, Knob, MaxLevel, Raw, Clamped);
		}
		CheckMonotonic(Report, Start, false);
	}

	// Knob 2: region cap = L_base + k_recovered * tier, tier = 0..20.
	{
		const FName Knob(TEXT("RegionCap"));
		const int32 Start = Report.Samples.Num();
		for (int32 Tier = 0; Tier <= 20; ++Tier)
		{
			const double Raw = static_cast<double>(
				Tuning.RegionBaseCap + Tuning.RegionBonusPerTier * Tier);
			const double Clamped = static_cast<double>(FDayTenMath::RegionLevelCap(Tier, Tuning));
			AddSample(Report, Knob, Tier, Raw, Clamped);
		}
		CheckMonotonic(Report, Start, true);
	}

	// Awakening p(t) = p_base + (p_cap - p_base) * (1 - e^(-k*t)), t = 0..1000 days.
	{
		const FName Knob(TEXT("AwakeningRate"));
		const int32 Start = Report.Samples.Num();
		for (int32 Day = 0; Day <= 1000; ++Day)
		{
			const double T = static_cast<double>(Day);
			const double Raw = Tuning.AwakenBaseRate +
				(Tuning.AwakenCapRate - Tuning.AwakenBaseRate) *
				(1.0 - FMath::Exp(-Tuning.AwakenGrowthK * T));
			const double Clamped = FDayTenMath::AwakeningChance(T, Tuning);
			AddSample(Report, Knob, Day, Raw, Clamped);
		}
		CheckMonotonic(Report, Start, true);
	}

	// Explicit saturation guard bounds: below limit, above positive limit, below negative limit.
	{
		const FName Knob(TEXT("SaturationGuard"));
		const double Probes[] = {1e6, 1e12, -1e12};
		for (double Value : Probes)
		{
			AddSample(Report, Knob, 0, Value, FDayTenMath::SaturateForEngineFloat(Value, Tuning));
		}
	}

	return Report;
}

FString FNDTelemetryLogic::Summarize(const FKnobSaturationReport& Report)
{
	return FString::Printf(
		TEXT("samples=%d clamp=%d nonfinite=%d monotonicity=%d max=%.3e"),
		Report.Samples.Num(), Report.ClampCount, Report.NonFiniteCount,
		Report.MonotonicityViolations, Report.MaxObservedValue);
}
