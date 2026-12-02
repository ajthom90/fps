#include "Misc/AutomationTest.h"
#include "SGBotTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSGBotMathTest, "Stormglass.Bots.Math",
	EAutomationTestFlags::EngineFilter | EAutomationTestFlags_ApplicationContextMask)

bool FSGBotMathTest::RunTest(const FString& Parameters)
{
	// Teams: same team is friendly, different teams and free-for-all are not.
	TestFalse(TEXT("same team"), SGBotMath::AreHostile(1, 1));
	TestTrue(TEXT("different teams"), SGBotMath::AreHostile(0, 1));
	TestTrue(TEXT("free-for-all against its own kind"), SGBotMath::AreHostile(SGBotMath::NoTeam, SGBotMath::NoTeam));

	// Turning: closes on the target without overshooting, by the short way, no faster than the cap.
	float Angle = 0.f;
	for (int32 Frame = 0; Frame < 120; ++Frame)
	{
		const float Next = SGBotMath::StepAngle(Angle, 30.f, 1.f / 60.f, 0.1f, 400.f);
		TestTrue(TEXT("never overshoots"), Next >= Angle && Next <= 30.f + 1e-3f);
		TestTrue(TEXT("never faster than the cap"), Next - Angle <= 400.f / 60.f + 1e-3f);
		Angle = Next;
	}
	TestEqual(TEXT("arrives"), Angle, 30.f, 0.05f);
	TestTrue(TEXT("short way round"), SGBotMath::StepAngle(170.f, -170.f, 1.f / 60.f, 0.1f, 400.f) > 170.f);
	TestEqual(TEXT("capped"), SGBotMath::StepAngle(0.f, 180.f, 0.1f, 0.01f, 100.f), 10.f, 1e-3f);
	TestEqual(TEXT("no time, no turn"), SGBotMath::StepAngle(5.f, 90.f, 0.f, 0.1f, 400.f), 5.f, 1e-6f);

	// Noticing: nothing outside the cone or beyond range, slower at the edge and far away, always when close.
	FSGBotTuning Tuning;
	TestEqual(TEXT("behind"), SGBotMath::NoticeRate(Tuning, 1000.f, 170.f, false, false, false), 0.f);
	TestEqual(TEXT("too far"), SGBotMath::NoticeRate(Tuning, Tuning.SightRangeCm + 1.f, 0.f, false, false, false), 0.f);
	TestTrue(TEXT("close behind"), SGBotMath::NoticeRate(Tuning, Tuning.CloseSenseCm - 1.f, 170.f, false, false, false) > 0.f);
	const float Centre = SGBotMath::NoticeRate(Tuning, 1000.f, 0.f, false, false, false);
	TestTrue(TEXT("edge slower than centre"), SGBotMath::NoticeRate(Tuning, 1000.f, Tuning.SightHalfAngleDeg - 1.f, false, false, false) < Centre);
	TestTrue(TEXT("far slower than near"), SGBotMath::NoticeRate(Tuning, 8000.f, 0.f, false, false, false) < Centre);
	TestTrue(TEXT("firing is noticed sooner"), SGBotMath::NoticeRate(Tuning, 1000.f, 0.f, false, true, false) > Centre);
	TestTrue(TEXT("alert notices sooner"), SGBotMath::NoticeRate(Tuning, 1000.f, 0.f, false, false, true) > Centre);
	// In plain view, close and straight ahead, it takes about NoticeSeconds.
	TestEqual(TEXT("plain view"), 1.f / SGBotMath::NoticeRate(Tuning, 0.f, 0.f, false, false, false), Tuning.NoticeSeconds, 1e-3f);

	// Bursts shorten with range.
	int32 NearMin = 0, NearMax = 0, FarMin = 0, FarMax = 0;
	SGBotMath::BurstShots(300.f, NearMin, NearMax);
	SGBotMath::BurstShots(6000.f, FarMin, FarMax);
	TestTrue(TEXT("burst ranges are ordered"), NearMin <= NearMax && FarMin <= FarMax && FarMin >= 1);
	TestTrue(TEXT("long bursts close, taps far"), NearMin > FarMax);

	// The fire cone narrows with range but never below a degree.
	TestTrue(TEXT("cone narrows"), SGBotMath::FireConeDeg(500.f) > SGBotMath::FireConeDeg(3000.f));
	TestEqual(TEXT("cone floor"), SGBotMath::FireConeDeg(9000.f), 1.f, 1e-6f);

	// Footsteps: creeping is silent, walking carries, sprinting carries further.
	TestEqual(TEXT("creeping"), SGBotMath::FootstepRadius(Tuning, 270.f, 450.f), 0.f);
	TestEqual(TEXT("walking"), SGBotMath::FootstepRadius(Tuning, 450.f, 450.f), Tuning.FootstepHearingCm);
	TestEqual(TEXT("sprinting"), SGBotMath::FootstepRadius(Tuning, 680.f, 450.f), Tuning.SprintHearingCm);

	// Distance to a segment, and how far along it.
	double Along = 0.0;
	TestEqual(TEXT("beside the middle"), SGBotMath::DistanceToSegment(FVector(500, 30, 0), FVector::ZeroVector, FVector(1000, 0, 0), &Along), 30.0, 1e-6);
	TestEqual(TEXT("along"), Along, 500.0, 1e-6);
	TestEqual(TEXT("past the end"), SGBotMath::DistanceToSegment(FVector(1100, 0, 0), FVector::ZeroVector, FVector(1000, 0, 0), &Along), 100.0, 1e-6);
	TestEqual(TEXT("before the start"), SGBotMath::DistanceToSegment(FVector(-40, 0, 0), FVector::ZeroVector, FVector(1000, 0, 0), &Along), 40.0, 1e-6);
	TestEqual(TEXT("zero-length segment"), SGBotMath::DistanceToSegment(FVector(0, 0, 7), FVector::ZeroVector, FVector::ZeroVector), 7.0, 1e-6);
	return true;
}

#endif
