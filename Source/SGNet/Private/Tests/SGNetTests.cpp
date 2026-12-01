#include "Misc/AutomationTest.h"
#include "SGHitboxMath.h"
#include "SGLagCompensationSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSGHitboxMathTest, "Stormglass.Net.HitboxMath",
	EAutomationTestFlags::EngineFilter | EAutomationTestFlags_ApplicationContextMask)

bool FSGHitboxMathTest::RunTest(const FString& Parameters)
{
	double Distance = 0.0;

	// Sphere straight ahead.
	TestTrue(TEXT("sphere hit"), SGHitboxMath::RaySphere(FVector::ZeroVector, FVector::ForwardVector, 1000.0, FVector(500, 0, 0), 10.0, Distance));
	TestEqual(TEXT("sphere entry"), Distance, 490.0, 1e-6);
	TestFalse(TEXT("sphere miss to the side"), SGHitboxMath::RaySphere(FVector::ZeroVector, FVector::ForwardVector, 1000.0, FVector(500, 11, 0), 10.0, Distance));
	TestFalse(TEXT("sphere beyond range"), SGHitboxMath::RaySphere(FVector::ZeroVector, FVector::ForwardVector, 400.0, FVector(500, 0, 0), 10.0, Distance));
	TestFalse(TEXT("sphere behind"), SGHitboxMath::RaySphere(FVector::ZeroVector, FVector::ForwardVector, 1000.0, FVector(-500, 0, 0), 10.0, Distance));

	// Vertical capsule (axis z in [-50, 50], radius 30) at x = 500.
	const FVector A(500, 0, -50), B(500, 0, 50);
	TestTrue(TEXT("capsule body"), SGHitboxMath::RayCapsule(FVector::ZeroVector, FVector::ForwardVector, 1000.0, A, B, 30.0, Distance));
	TestEqual(TEXT("capsule body entry"), Distance, 470.0, 1e-6);
	TestTrue(TEXT("capsule top cap"), SGHitboxMath::RayCapsule(FVector(0, 0, 70), FVector::ForwardVector, 1000.0, A, B, 30.0, Distance));
	TestFalse(TEXT("capsule above"), SGHitboxMath::RayCapsule(FVector(0, 0, 81), FVector::ForwardVector, 1000.0, A, B, 30.0, Distance));
	TestFalse(TEXT("capsule beside"), SGHitboxMath::RayCapsule(FVector(0, 31, 0), FVector::ForwardVector, 1000.0, A, B, 30.0, Distance));
	// Ray along the axis from above hits the top cap.
	TestTrue(TEXT("capsule along axis"), SGHitboxMath::RayCapsule(FVector(500, 0, 500), -FVector::UpVector, 1000.0, A, B, 30.0, Distance));
	TestEqual(TEXT("capsule along axis entry"), Distance, 420.0, 1e-6);
	// Diagonal ray grazing the body.
	const FVector Diagonal = FVector(1, 1, 0).GetSafeNormal();
	TestTrue(TEXT("capsule diagonal"), SGHitboxMath::RayCapsule(FVector(0, -500, 0), Diagonal, 2000.0, A, B, 30.0, Distance));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSGViewTimeTest, "Stormglass.Net.ViewTime",
	EAutomationTestFlags::EngineFilter | EAutomationTestFlags_ApplicationContextMask)

bool FSGViewTimeTest::RunTest(const FString& Parameters)
{
	FSGViewTimeInput Base;
	Base.LastCompletedFrame = 1000;
	Base.AckedFrame = 994;            // ~100 ms round trip at 60 Hz
	Base.ClaimedAckFrame = 994;
	Base.ClaimedRenderFrame = 992.4;  // 2 frames of interpolation plus 0.4 frame between packets
	Base.InterpolationFrames = 2.0;
	Base.TickRate = 60.0;
	Base.MaxRewindSeconds = 0.2;

	{
		const FSGViewTimeResult R = USGLagCompensationSubsystem::ResolveViewTime(Base);
		TestEqual(TEXT("honest claim accepted"), R.Verdict, ESGViewTimeVerdict::Accepted);
		TestEqual(TEXT("rewinds to the claimed render frame"), R.RewindFrame, 992.4, 1e-9);
		TestEqual(TEXT("rewind seconds"), R.RewindSeconds, 7.6 / 60.0, 1e-9);
	}
	{
		FSGViewTimeInput In = Base;
		In.ClaimedAckFrame = 990;
		In.ClaimedRenderFrame = 988;
		TestEqual(TEXT("claiming an older ack for extra rewind is rejected"), USGLagCompensationSubsystem::ResolveViewTime(In).Verdict, ESGViewTimeVerdict::RejectedAckMismatch);
	}
	{
		FSGViewTimeInput In = Base;
		In.ClaimedRenderFrame = 990.5;
		TestEqual(TEXT("render frame inconsistent with interpolation delay is rejected"), USGLagCompensationSubsystem::ResolveViewTime(In).Verdict, ESGViewTimeVerdict::RejectedRenderMismatch);
	}
	{
		FSGViewTimeInput In = Base;
		In.ClaimedAckFrame = 993;
		In.ClaimedRenderFrame = 991.2;
		TestEqual(TEXT("one tick of slack is allowed"), USGLagCompensationSubsystem::ResolveViewTime(In).Verdict, ESGViewTimeVerdict::Accepted);
	}
	{
		FSGViewTimeInput In = Base;
		In.ClaimedAckFrame = 1001;
		TestEqual(TEXT("future frames are rejected"), USGLagCompensationSubsystem::ResolveViewTime(In).Verdict, ESGViewTimeVerdict::RejectedFutureFrame);
	}
	{
		// 250 ms round trip: honest, but beyond the 200 ms cap.
		FSGViewTimeInput In = Base;
		In.AckedFrame = 985;
		In.ClaimedAckFrame = 985;
		In.ClaimedRenderFrame = 983.0;
		const FSGViewTimeResult R = USGLagCompensationSubsystem::ResolveViewTime(In);
		TestEqual(TEXT("high latency is clamped"), R.Verdict, ESGViewTimeVerdict::AcceptedClamped);
		TestEqual(TEXT("clamped rewind frame"), R.RewindFrame, 988.0, 1e-9);
		TestEqual(TEXT("clamped rewind seconds"), R.RewindSeconds, 0.2, 1e-9);
	}
	{
		FSGViewTimeInput In = Base;
		In.AckedFrame.Reset();
		In.RoundTripSeconds = 0.1;
		const FSGViewTimeResult R = USGLagCompensationSubsystem::ResolveViewTime(In);
		TestTrue(TEXT("round-trip fallback accepts an honest claim"), R.IsAccepted() && R.bUsedRoundTripFallback);
	}
	return true;
}

#endif
