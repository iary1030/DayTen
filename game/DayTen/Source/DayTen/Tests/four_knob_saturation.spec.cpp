#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include <type_traits>

#include "../FND/Contracts/FNDContractsSubsystem.h"
#include "../FND/Contracts/FNDContractsTypes.h"
#include "../FND/DataConfig/FNDTelemetryLogic.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenFourKnobSaturationTest,
	TEXT("DayTen.FND.DataConfig.FourKnobSameSourceAndSaturation"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	bool Near(double A, double B, double Tol = 1e-9)
	{
		return FMath::Abs(A - B) <= Tol;
	}

	bool SameSample(const FKnobSaturationSample& A, const FKnobSaturationSample& B)
	{
		return A.Knob == B.Knob && A.Level == B.Level &&
			A.bClamped == B.bClamped && A.bFinite == B.bFinite &&
			Near(A.RawValue, B.RawValue) && Near(A.ClampedValue, B.ClampedValue);
	}

	// ADR-005 single-source contract: every FDayTenMath formula takes the tuning
	// struct by const reference; no independent knob copies may exist.
	static_assert(std::is_same_v<decltype(&FDayTenMath::DevourRequiredUnits),
		double (*)(int32, const FDayTenTuning&)>);
	static_assert(std::is_same_v<decltype(&FDayTenMath::AwakeningChance),
		double (*)(double, const FDayTenTuning&)>);
	static_assert(std::is_same_v<decltype(&FDayTenMath::StrengthMultiplier),
		double (*)(int32, const FDayTenTuning&)>);
	static_assert(std::is_same_v<decltype(&FDayTenMath::SaturateForEngineFloat),
		double (*)(double, const FDayTenTuning&)>);
	static_assert(std::is_same_v<decltype(&FDayTenMath::RegionLevelCap),
		int32 (*)(int32, const FDayTenTuning&)>);
	static_assert(std::is_same_v<decltype(&FDayTenMath::HordeScaleFactor),
		double (*)(int32, const FDayTenTuning&)>);
	static_assert(std::is_same_v<decltype(&FDayTenMath::DevourContribution),
		double (*)(double, int32, int32, const FDayTenTuning&)>);
}

bool FDayTenFourKnobSaturationTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;

	// ---- 1. Frozen knob defaults (GDD / ADR-005 / decision #2) -----------
	TestTrue(TEXT("knob 1 strength curve defaults match ADR-005"),
		Near(Tuning.StrengthAttr0, 1.0) && Near(Tuning.StrengthA, 0.15) &&
		Near(Tuning.StrengthB, 0.8));
	TestTrue(TEXT("knob 2 region cap defaults match ADR-005"),
		Tuning.RegionBaseCap == 6 && Tuning.RegionBonusPerTier == 2);
	TestTrue(TEXT("knob 3 horde scale defaults match ADR-005"),
		Tuning.HordeBaseSize == 30 && Near(Tuning.HordeScaleC, 0.08) &&
		Tuning.HordeRefLevel == 3 && Near(Tuning.HordeMinScale, 0.3));
	TestTrue(TEXT("knob 4 devour decay defaults match ADR-005"),
		Near(Tuning.DevourBase, 10.0) && Near(Tuning.DevourMultiplier, 2.0) &&
		Near(Tuning.DevourDecay, 0.5));
	TestTrue(TEXT("numeric safety and awakening defaults match ADR-005"),
		Near(Tuning.SaturationLimit, 1e9, 1.0) &&
		Tuning.MathGuardMaxExponent == 60 &&
		Near(Tuning.AwakenBaseRate, 0.00001, 1e-9) &&
		Near(Tuning.AwakenCapRate, 0.01) &&
		Near(Tuning.AwakenGrowthK, 0.05) &&
		Near(Tuning.AwakenEvalStepDays, 0.1) &&
		Tuning.NucleiBodyCost == 100 && Tuning.NucleiPrimerCost == 1);
	TestTrue(TEXT("decision #2 intensity thresholds are maxLevel cutoffs"),
		Near(Tuning.HordeIntensityWeakMax, 4.0) &&
		Near(Tuning.HordeIntensityMediumMax, 7.0));

	// ---- 2. EvaluateFourKnobs report invariants -------------------------
	const FKnobSaturationReport Report = FNDTelemetryLogic::EvaluateFourKnobs(Tuning);
	TestTrue(TEXT("report contains samples"), Report.Samples.Num() > 0);

	TArray<FName> Seen;
	int32 CanonicalKnobHits = 0;
	int32 DevourHighLevelClamps = 0;
	int32 HordeHighLevelClamps = 0;
	bool bAllFinite = true;
	bool bAllBounded = true;
	bool bAllNamed = true;
	bool bHighLevelFiniteAndBounded = true;
	for (const FKnobSaturationSample& Sample : Report.Samples)
	{
		Seen.AddUnique(Sample.Knob);
		if (Sample.Knob == NAME_None)
		{
			bAllNamed = false;
		}
		if (!Sample.bFinite || Sample.bClamped !=
			(!FMath::IsFinite(Sample.RawValue) ||
				FMath::Abs(Sample.RawValue - Sample.ClampedValue) > 1e-9))
		{
			bAllFinite = false;
		}
		if (Sample.ClampedValue > Report.MaxObservedValue + 1e-9)
		{
			bAllBounded = false;
		}
		if (Sample.Level >= 1000 &&
			(!Sample.bFinite || Sample.ClampedValue > Tuning.SaturationLimit))
		{
			bHighLevelFiniteAndBounded = false;
		}
		if (Sample.bClamped && Sample.Knob == FName(TEXT("DevourThreshold")) &&
			Sample.Level >= 28)
		{
			++DevourHighLevelClamps;
		}
		if (Sample.bClamped && Sample.Knob == FName(TEXT("HordeScale")) &&
			Sample.Level >= 16)
		{
			++HordeHighLevelClamps;
		}
	}

	// The four canonical knobs each have samples; the two additional probe
	// groups (AwakeningRate, SaturationGuard) are required by Story 4.3a.
	const FName Canonical[] = {
		FName(TEXT("StrengthCurve")), FName(TEXT("DevourThreshold")),
		FName(TEXT("HordeScale")), FName(TEXT("RegionCap"))};
	for (const FName& Name : Canonical)
	{
		if (Seen.Contains(Name))
		{
			++CanonicalKnobHits;
		}
	}
	TestTrue(TEXT("all four canonical knobs are sampled"),
		bAllNamed && CanonicalKnobHits == 4 &&
		Seen.Contains(FName(TEXT("AwakeningRate"))) &&
		Seen.Contains(FName(TEXT("SaturationGuard"))) && Seen.Num() == 6);
	TestTrue(TEXT("all samples are finite and NonFiniteCount is zero"),
		bAllFinite && Report.NonFiniteCount == 0);
	TestTrue(TEXT("monotonicity check is clean"),
		Report.MonotonicityViolations == 0);
	TestTrue(TEXT("clamped values stay within MaxObservedValue"),
		bAllBounded && Near(Report.MaxObservedValue, Tuning.SaturationLimit, 1.0));

	// F(n) and horde scale hit engine/range clamps at high levels; the
	// strength curve at n=1000000 stays finite below SaturationLimit
	// (raw ~= 9465.36 with frozen b=0.8), so it is a guard probe, not a clamp.
	TestTrue(TEXT("saturation clamping is observed at high levels and counted"),
		Report.ClampCount >= 1 && DevourHighLevelClamps > 0 &&
		HordeHighLevelClamps > 0 && bHighLevelFiniteAndBounded);

	// ---- 3. SaturateForEngineFloat bounds -------------------------------
	const double PosClamped = FDayTenMath::SaturateForEngineFloat(1e12, Tuning);
	const double NegClamped = FDayTenMath::SaturateForEngineFloat(-1e12, Tuning);
	const double InRange = FDayTenMath::SaturateForEngineFloat(1e6, Tuning);
	TestTrue(TEXT("positive saturation clamps to +SaturationLimit"),
		FMath::IsFinite(PosClamped) && Near(PosClamped, Tuning.SaturationLimit, 1.0));
	TestTrue(TEXT("negative saturation clamps to -SaturationLimit"),
		FMath::IsFinite(NegClamped) && Near(NegClamped, -Tuning.SaturationLimit, 1.0));
	TestTrue(TEXT("in-range value passes through unchanged"),
		FMath::IsFinite(InRange) && Near(InRange, 1e6, 1e-3));

	// ---- 4. Summarize and determinism -----------------------------------
	const FString Summary = FNDTelemetryLogic::Summarize(Report);
	TestTrue(TEXT("summary is non-empty and carries telemetry counters"),
		!Summary.IsEmpty() && Summary.Contains(TEXT("clamp=")) &&
		Summary.Contains(TEXT("nonfinite=")) &&
		Summary.Contains(TEXT("monotonicity=")));
	const FKnobSaturationReport Repeat = FNDTelemetryLogic::EvaluateFourKnobs(Tuning);
	bool bDeterministic = Report.Samples.Num() == Repeat.Samples.Num() &&
		Report.ClampCount == Repeat.ClampCount &&
		Report.NonFiniteCount == Repeat.NonFiniteCount &&
		Report.MonotonicityViolations == Repeat.MonotonicityViolations &&
		Near(Report.MaxObservedValue, Repeat.MaxObservedValue);
	for (int32 i = 0; bDeterministic && i < Report.Samples.Num(); ++i)
	{
		bDeterministic = SameSample(Report.Samples[i], Repeat.Samples[i]);
	}
	TestTrue(TEXT("four-knob evaluation is deterministic"), bDeterministic);

	// ---- 5. Single-source producer isolation ----------------------------
	TestTrue(TEXT("IF-1/IF-3/IF-6 producers stay isolated from tuning"),
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF1_Horde,
			IFExpectedProducer(EIFKind::IF1_Horde)) &&
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF3_City,
			IFExpectedProducer(EIFKind::IF3_City)) &&
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF6_AbilityNuclei,
			IFExpectedProducer(EIFKind::IF6_AbilityNuclei)) &&
		!UFNDContractsSubsystem::IsProducerValid(EIFKind::IF1_Horde,
			IFExpectedProducer(EIFKind::IF3_City)) &&
		!UFNDContractsSubsystem::IsProducerValid(EIFKind::IF3_City,
			IFExpectedProducer(EIFKind::IF1_Horde)));

	return true;
}

#endif // WITH_AUTOMATION_WORKER
