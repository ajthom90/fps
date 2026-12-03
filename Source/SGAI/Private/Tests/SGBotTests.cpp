#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SGBotTuning.h"
#include "SGTuning.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSGBotMathTest, "Stormglass.Bots.Math",
	EAutomationTestFlags::EngineFilter | EAutomationTestFlags_ApplicationContextMask)

bool FSGBotMathTest::RunTest(const FString& Parameters)
{
	// Teams: same team is friendly, different teams and free-for-all are not.
	TestFalse(TEXT("same team"), SGBotMath::AreHostile(1, 1));
	TestTrue(TEXT("different teams"), SGBotMath::AreHostile(0, 1));
	TestTrue(TEXT("free-for-all against its own kind"), SGBotMath::AreHostile(SGBotMath::NoTeam, SGBotMath::NoTeam));
	TestTrue(TEXT("free-for-all against a team"), SGBotMath::AreHostile(SGBotMath::NoTeam, 1));
	TestTrue(TEXT("a team against free-for-all"), SGBotMath::AreHostile(1, SGBotMath::NoTeam));
	TestFalse(TEXT("players with players"), SGBotMath::AreHostile(SGBotMath::PlayerTeam, SGBotMath::PlayerTeam));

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
	{
		// A big turn does run at the cap, exactly, until the approach takes over near the end.
		float Turn = 0.f;
		int32 CappedFrames = 0;
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			const float Next = SGBotMath::StepAngle(Turn, 170.f, 1.f / 60.f, 0.1f, 400.f);
			TestTrue(TEXT("big turn: never faster than the cap"), Next - Turn <= 400.f / 60.f + 1e-3f);
			CappedFrames += FMath::IsNearlyEqual(Next - Turn, 400.f / 60.f, 1e-3f) ? 1 : 0;
			Turn = Next;
		}
		TestTrue(TEXT("big turn: most of it is at the cap"), CappedFrames >= 15);
		TestTrue(TEXT("big turn: and it gets there"), Turn > 165.f);
	}
	TestTrue(TEXT("short way round"), SGBotMath::StepAngle(170.f, -170.f, 1.f / 60.f, 0.1f, 400.f) > 170.f);
	TestEqual(TEXT("capped"), SGBotMath::StepAngle(0.f, 180.f, 0.1f, 0.01f, 100.f), 10.f, 1e-3f);
	TestEqual(TEXT("no time, no turn"), SGBotMath::StepAngle(5.f, 90.f, 0.f, 0.1f, 400.f), 5.f, 1e-6f);
	{
		// The other way: closes downward without overshooting.
		float Down = 0.f;
		for (int32 Frame = 0; Frame < 120; ++Frame)
		{
			const float Next = SGBotMath::StepAngle(Down, -30.f, 1.f / 60.f, 0.1f, 400.f);
			TestTrue(TEXT("negative: never overshoots"), Next <= Down && Next >= -30.f - 1e-3f);
			Down = Next;
		}
		TestEqual(TEXT("negative: arrives"), Down, -30.f, 0.05f);
		TestEqual(TEXT("negative: capped"), SGBotMath::StepAngle(0.f, -170.f, 0.1f, 0.01f, 100.f), -10.f, 1e-3f);
		// Across the +/-180 seam: 20 degrees the short way, ending past 180.
		TestEqual(TEXT("wrap past 180"), float(FRotator::NormalizeAxis(SGBotMath::StepAngle(170.f, -170.f, 1.f, 0.f, 1000.f))), -170.f, 1e-3f);
		TestTrue(TEXT("wrap the other way"), SGBotMath::StepAngle(-170.f, 170.f, 1.f / 60.f, 0.1f, 400.f) < -170.f);
		// No smoothing: straight there, but still no faster than the cap.
		TestEqual(TEXT("zero smoothing"), SGBotMath::StepAngle(0.f, 5.f, 1.f / 60.f, 0.f, 400.f), 5.f, 1e-4f);
		TestEqual(TEXT("zero smoothing, capped"), SGBotMath::StepAngle(0.f, 50.f, 1.f / 60.f, 0.f, 600.f), 10.f, 1e-3f);
		// The same turn in the same time, whatever the frame rate.
		float At30 = 0.f, At120 = 0.f;
		for (int32 Frame = 0; Frame < 15; ++Frame)
		{
			At30 = SGBotMath::StepAngle(At30, 30.f, 1.f / 30.f, 0.1f, 4000.f);
		}
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			At120 = SGBotMath::StepAngle(At120, 30.f, 1.f / 120.f, 0.1f, 4000.f);
		}
		TestEqual(TEXT("frame-rate independent"), At30, At120, 1e-2f);
		TestEqual(TEXT("half a second is five time constants"), At30, 30.f * (1.f - FMath::Exp(-5.f)), 1e-2f);
	}

	// Tracking a crossing target: how far behind the view settles, in cm at the target, for a bot with
	// the given aim lag and lead. The target walks across at 450 cm/s, 20 m away.
	{
		const auto Trail = [](float SmoothingSeconds, float Lead, float FramesPerSecond)
		{
			const float DeltaTime = 1.f / FramesPerSecond;
			const FVector Velocity(0.f, 450.f, 0.f);
			FVector Target(2000.f, -900.f, 0.f);
			float View = float(FMath::RadiansToDegrees(FMath::Atan2(Target.Y, Target.X)));
			float Worst = 0.f;
			const int32 Frames = FMath::RoundToInt32(4.f * FramesPerSecond);
			for (int32 Frame = 0; Frame < Frames; ++Frame)
			{
				Target += Velocity * DeltaTime;
				float YawRate = 0.f, PitchRate = 0.f;
				SGBotMath::AngularRates(Target, Velocity, YawRate, PitchRate);
				const float Desired = float(FMath::RadiansToDegrees(FMath::Atan2(Target.Y, Target.X)));
				View = SGBotMath::TrackAngle(View, Desired, YawRate, DeltaTime, SmoothingSeconds, 400.f, Lead);
				// Once settled (the second half of the pass, which crosses straight ahead).
				if (Frame > Frames / 2)
				{
					Worst = FMath::Max(Worst, float(FMath::Abs(FMath::DegreesToRadians(Desired - View)) * Target.Size()));
				}
			}
			return Worst;
		};
		const FSGBotTuning Regular;
		const float RegularTrail = Trail(Regular.AimSmoothingSeconds, Regular.TrackingLead, 60.f);
		const float RecruitTrail = Trail(0.16f, 0.4f, 60.f);
		const float NoLeadTrail = Trail(Regular.AimSmoothingSeconds, 0.f, 60.f);
		TestTrue(TEXT("a Regular stays within 20 cm of a walker crossing at 20 m"), RegularTrail < 20.f);
		TestTrue(TEXT("a Regular still trails a little"), RegularTrail > 5.f);
		TestTrue(TEXT("a Recruit trails further"), RecruitTrail > RegularTrail + 15.f);
		TestEqual(TEXT("without lead the trail is speed x lag"), NoLeadTrail, 450.f * Regular.AimSmoothingSeconds, 6.f);
		TestEqual(TEXT("with full lead there is no trail"), Trail(Regular.AimSmoothingSeconds, 1.f, 60.f), 0.f, 1.f);
		TestEqual(TEXT("tracking is frame-rate independent"), Trail(Regular.AimSmoothingSeconds, Regular.TrackingLead, 30.f), RegularTrail, 2.f);
		// A still target: tracking is plain StepAngle.
		TestEqual(TEXT("no rate, plain step"), SGBotMath::TrackAngle(0.f, 30.f, 0.f, 1.f / 60.f, 0.1f, 400.f, 0.7f), SGBotMath::StepAngle(0.f, 30.f, 1.f / 60.f, 0.1f, 400.f), 1e-6f);
		TestEqual(TEXT("lead is capped too"), SGBotMath::TrackAngle(0.f, 0.f, 5000.f, 0.1f, 0.1f, 100.f, 1.f), 10.f, 1e-3f);

		// Angular rates: sideways motion turns the yaw, climbing turns the pitch, motion along the line turns neither.
		float YawRate = 0.f, PitchRate = 0.f;
		SGBotMath::AngularRates(FVector(1000, 0, 0), FVector(0, 100, 0), YawRate, PitchRate);
		TestEqual(TEXT("yaw rate"), YawRate, FMath::RadiansToDegrees(0.1f), 1e-3f);
		TestEqual(TEXT("no pitch rate from sideways motion"), PitchRate, 0.f, 1e-4f);
		SGBotMath::AngularRates(FVector(1000, 0, 0), FVector(0, 0, 100), YawRate, PitchRate);
		TestEqual(TEXT("pitch rate"), PitchRate, FMath::RadiansToDegrees(0.1f), 1e-3f);
		TestEqual(TEXT("no yaw rate from climbing"), YawRate, 0.f, 1e-4f);
		SGBotMath::AngularRates(FVector(600, 800, 300), FVector(60, 80, 30), YawRate, PitchRate);
		TestEqual(TEXT("along the line: no yaw"), YawRate, 0.f, 1e-4f);
		TestEqual(TEXT("along the line: no pitch"), PitchRate, 0.f, 1e-4f);
		SGBotMath::AngularRates(FVector(0, -1000, 0), FVector(100, 0, 0), YawRate, PitchRate);
		TestTrue(TEXT("yaw rate sign follows FRotator"), YawRate > 0.f);
		SGBotMath::AngularRates(FVector(0, 0, 0.5), FVector(100, 0, 0), YawRate, PitchRate);
		TestEqual(TEXT("on top of the viewer: no rate"), YawRate, 0.f);
	}

	// Recoil debt: the kick a bot has not pulled back yet.
	{
		TestEqual(TEXT("debt seconds, Regular"), SGBotMath::RecoilDebtSeconds(0.5f), 0.24f, 1e-5f);
		TestEqual(TEXT("debt seconds, Recruit"), SGBotMath::RecoilDebtSeconds(0.25f), 0.48f, 1e-5f);
		TestEqual(TEXT("debt seconds, Veteran"), SGBotMath::RecoilDebtSeconds(0.75f), 0.16f, 1e-5f);
		TestTrue(TEXT("no control still recovers eventually"), SGBotMath::RecoilDebtSeconds(0.f) < 3.f);
		// Sustained fire at 7 degrees of kick a second settles near kick rate x time constant.
		const auto Climb = [](float RecoilControl, float FramesPerSecond)
		{
			float Debt = 0.f;
			for (int32 Frame = 0; Frame < FMath::RoundToInt32(4.f * FramesPerSecond); ++Frame)
			{
				Debt = SGBotMath::StepRecoilDebt(Debt, 7.f / FramesPerSecond, 1.f / FramesPerSecond, RecoilControl);
			}
			return Debt;
		};
		TestEqual(TEXT("Recruit climbs about 3.4 degrees"), Climb(0.25f, 60.f), 7.f * 0.48f, 0.02f);
		TestEqual(TEXT("Regular climbs about 1.7 degrees"), Climb(0.5f, 60.f), 7.f * 0.24f, 0.02f);
		TestEqual(TEXT("Veteran climbs about 1.1 degrees"), Climb(0.75f, 60.f), 7.f * 0.16f, 0.02f);
		// It used to be 1.57 degrees at 30 frames a second against 1.65 at 120.
		TestEqual(TEXT("climb is frame-rate independent"), Climb(0.5f, 30.f), Climb(0.5f, 120.f), 0.01f);
		TestEqual(TEXT("at 30 frames a second too"), Climb(0.5f, 30.f), 7.f * 0.24f, 0.02f);
		// After the burst it decays to nothing, and never goes below the target.
		float Debt = 2.f;
		for (int32 Frame = 0; Frame < 120; ++Frame)
		{
			const float Next = SGBotMath::StepRecoilDebt(Debt, 0.f, 1.f / 60.f, 0.5f);
			TestTrue(TEXT("debt only shrinks"), Next <= Debt && Next >= 0.f);
			Debt = Next;
		}
		TestEqual(TEXT("debt is paid"), Debt, 0.f, 1e-2f);
		TestEqual(TEXT("one time constant"), SGBotMath::StepRecoilDebt(1.f, 0.f, 0.24f, 0.5f), FMath::Exp(-1.f), 1e-4f);
		// The weapon's own recovery cancels debt but cannot turn it into a dive.
		TestEqual(TEXT("recovery cancels debt"), SGBotMath::StepRecoilDebt(1.f, -0.4f, 0.f, 0.5f, false), 0.6f, 1e-6f);
		TestEqual(TEXT("recovery cannot flip the sign"), SGBotMath::StepRecoilDebt(0.3f, -0.5f, 0.f, 0.5f, false), 0.f, 1e-6f);
		TestEqual(TEXT("sideways debt, the other sign"), SGBotMath::StepRecoilDebt(-0.3f, 0.5f, 0.f, 0.5f, false), 0.f, 1e-6f);
		// Found in the soaks: with the debt already paid, the weapon's recovery became debt the other
		// way and the view sagged up to 1.4 degrees under the target after a burst.
		TestEqual(TEXT("recovery with nothing owed is not debt"), SGBotMath::StepRecoilDebt(0.f, -0.5f, 0.f, 0.5f, false), 0.f, 1e-6f);
		TestEqual(TEXT("settling the same way as the debt adds nothing"), SGBotMath::StepRecoilDebt(0.4f, 0.2f, 0.f, 0.5f, false), 0.4f, 1e-6f);
		{
			// A whole recovery, frame by frame, never takes the debt below zero.
			float Owed = 0.2f;
			for (int32 Frame = 0; Frame < 60; ++Frame)
			{
				Owed = SGBotMath::StepRecoilDebt(Owed, -0.05f, 1.f / 60.f, 0.5f, false);
				TestTrue(TEXT("never below zero through a recovery"), Owed >= 0.f);
			}
		}
		// A shot's kick is debt whichever way it goes (the yaw pattern goes both ways).
		TestEqual(TEXT("a kick the other way is still a kick"), SGBotMath::StepRecoilDebt(0.f, -0.5f, 0.f, 0.5f, true), -0.5f, 1e-6f);
		TestEqual(TEXT("a kick across zero"), SGBotMath::StepRecoilDebt(-0.3f, 0.5f, 0.f, 0.5f, true), 0.2f, 1e-6f);
	}

	// What a bot forgets, and what it is not told.
	{
		const float Memory = 12.f;
		// (out of reach, witnessed, noticed, visible, seconds since info, memory, awareness, seconds since heard)
		TestTrue(TEXT("saw the enemy die: forgets it"), SGBotMath::ShouldForget(true, true, true, true, 0.0, Memory, 1.f, 0.0));
		TestTrue(TEXT("killed it unseen: forgets it"), SGBotMath::ShouldForget(true, true, true, false, 2.0, Memory, 1.f, 0.0));
		TestFalse(TEXT("someone else killed its quarry out of sight: still believes"), SGBotMath::ShouldForget(true, false, true, false, 2.0, Memory, 1.f, 0.0));
		TestTrue(TEXT("until the memory runs out"), SGBotMath::ShouldForget(true, false, true, false, 12.5, Memory, 1.f, 20.0));
		TestTrue(TEXT("dead, never noticed: nothing to remember"), SGBotMath::ShouldForget(true, false, false, false, 1.0, Memory, 0.6f, 0.5));
		TestFalse(TEXT("alive and in sight is never forgotten"), SGBotMath::ShouldForget(false, false, true, true, 100.0, Memory, 1.f, 100.0));
		TestFalse(TEXT("alive, out of sight, within memory"), SGBotMath::ShouldForget(false, false, true, false, 11.9, Memory, 1.f, 30.0));
		TestTrue(TEXT("alive, out of sight, past memory"), SGBotMath::ShouldForget(false, false, true, false, 12.1, Memory, 1.f, 30.0));
		TestFalse(TEXT("half-noticed, awareness left"), SGBotMath::ShouldForget(false, false, false, false, 100.0, Memory, 0.2f, 100.0));
		TestFalse(TEXT("half-noticed, faded but heard a moment ago"), SGBotMath::ShouldForget(false, false, false, false, 100.0, Memory, 0.f, 2.9));
		TestTrue(TEXT("half-noticed, faded and quiet"), SGBotMath::ShouldForget(false, false, false, false, 100.0, Memory, 0.f, 3.1));

		// Steps do not overwrite a fresh sighting: an enemy that has just gone round a corner is
		// still, for LostSeconds, exactly where the bot last saw it.
		const FSGBotTuning StepTuning;
		TestFalse(TEXT("steps a moment after losing sight do not move the enemy"), SGBotMath::MayStepsReplaceSighting(0.5, StepTuning.LostSeconds));
		TestFalse(TEXT("nor at exactly LostSeconds"), SGBotMath::MayStepsReplaceSighting(StepTuning.LostSeconds, StepTuning.LostSeconds));
		TestTrue(TEXT("once the sighting is stale they do"), SGBotMath::MayStepsReplaceSighting(StepTuning.LostSeconds + 0.1, StepTuning.LostSeconds));
		TestTrue(TEXT("an enemy never seen is placed by its steps"), SGBotMath::MayStepsReplaceSighting(1e9, StepTuning.LostSeconds));

		// Sounds re-place an unseen enemy only now and then.
		TestFalse(TEXT("a second shot a tenth of a second later does not re-place"), SGBotMath::MayFixPosition(0.1, SGBotMath::ShotFixSeconds));
		TestTrue(TEXT("half a second later it does"), SGBotMath::MayFixPosition(0.5, SGBotMath::ShotFixSeconds));
		TestTrue(TEXT("the first one always does"), SGBotMath::MayFixPosition(1e9, SGBotMath::ShotFixSeconds));
		TestFalse(TEXT("steps: not twice in a second"), SGBotMath::MayFixPosition(0.9, SGBotMath::FootstepFixSeconds));
		TestTrue(TEXT("steps: once a second"), SGBotMath::MayFixPosition(1.0, SGBotMath::FootstepFixSeconds));
		// A 14-round burst at 720 rounds a minute past an unseen bot: three fixes, not fourteen.
		int32 Fixes = 0;
		double LastFix = -1e9;
		for (int32 Shot = 0; Shot < 14; ++Shot)
		{
			const double When = Shot * 60.0 / 720.0;
			if (SGBotMath::MayFixPosition(When - LastFix, SGBotMath::ShotFixSeconds))
			{
				LastFix = When;
				++Fixes;
			}
		}
		TestEqual(TEXT("fixes from a 14-round burst"), Fixes, 3);
	}

	// Choosing a target.
	{
		// Shot from behind at 5 m while watching someone 30 m away: turn on the attacker.
		const double Attacker = SGBotMath::TargetScore(500.0, false, 0.3, false, true);
		const double Watched = SGBotMath::TargetScore(3000.0, true, 0.0, true, false);
		TestTrue(TEXT("the attacker behind beats the far target in view"), Attacker < Watched);
		TestTrue(TEXT("without the hit, the one in view keeps it"), SGBotMath::TargetScore(500.0, false, 0.3, false, false) > Watched);
		TestTrue(TEXT("nearer first"), SGBotMath::TargetScore(800.0, true, 0.0, false, false) < SGBotMath::TargetScore(1500.0, true, 0.0, false, false));
		TestTrue(TEXT("in sight beats remembered"), SGBotMath::TargetScore(2000.0, true, 0.0, false, false) < SGBotMath::TargetScore(1000.0, false, 1.0, false, false));
		TestTrue(TEXT("old memories fade"), SGBotMath::TargetScore(1000.0, false, 8.0, false, false) > SGBotMath::TargetScore(1000.0, false, 1.0, false, false));
		TestTrue(TEXT("sticks with its target against one slightly nearer"), SGBotMath::TargetScore(1000.0, true, 0.0, true, false) < SGBotMath::TargetScore(900.0, true, 0.0, false, false));
		TestTrue(TEXT("but not against one much nearer"), SGBotMath::TargetScore(1000.0, true, 0.0, true, false) > SGBotMath::TargetScore(500.0, true, 0.0, false, false));
	}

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
	TestEqual(TEXT("moving is noticed 1.3 times sooner"), SGBotMath::NoticeRate(Tuning, 1000.f, 0.f, true, false, false), Centre * 1.3f, 1e-4f);
	TestEqual(TEXT("firing is noticed 3 times sooner"), SGBotMath::NoticeRate(Tuning, 1000.f, 0.f, false, true, false), Centre * 3.f, 1e-4f);
	TestEqual(TEXT("the multipliers stack"), SGBotMath::NoticeRate(Tuning, 1000.f, 0.f, true, true, true), Centre * 1.3f * 3.f * 2.f, 1e-3f);
	// Boundaries: the edge of the cone and the limit of range are inside, a hair beyond is not.
	TestTrue(TEXT("at the cone's edge"), SGBotMath::NoticeRate(Tuning, 1000.f, Tuning.SightHalfAngleDeg, false, false, false) > 0.f);
	TestEqual(TEXT("just outside the cone"), SGBotMath::NoticeRate(Tuning, 1000.f, Tuning.SightHalfAngleDeg + 0.1f, false, false, false), 0.f);
	TestTrue(TEXT("at the limit of range"), SGBotMath::NoticeRate(Tuning, Tuning.SightRangeCm, 0.f, false, false, false) > 0.f);
	TestTrue(TEXT("at the close-sense limit, behind"), SGBotMath::NoticeRate(Tuning, Tuning.CloseSenseCm, 180.f, false, false, false) > 0.f);
	TestEqual(TEXT("just past the close-sense limit, behind"), SGBotMath::NoticeRate(Tuning, Tuning.CloseSenseCm + 1.f, 180.f, false, false, false), 0.f);
	TestEqual(TEXT("at the edge it takes NoticeEdgeScale times longer"), SGBotMath::NoticeRate(Tuning, 1000.f, Tuning.SightHalfAngleDeg, false, false, false) * Tuning.NoticeEdgeScale, Centre, 1e-3f);
	TestEqual(TEXT("at the range limit it takes NoticeFarScale times longer"), SGBotMath::NoticeRate(Tuning, Tuning.SightRangeCm, 0.f, false, false, false) * Tuning.NoticeFarScale * Tuning.NoticeSeconds, 1.f, 1e-3f);
	// A person does not see behind themselves: the default cone is narrower than a right angle a side.
	TestTrue(TEXT("default view is a forward cone"), Tuning.SightHalfAngleDeg <= 75.f);
	TestEqual(TEXT("level with the shoulder is out of view"), SGBotMath::NoticeRate(Tuning, 1000.f, 90.f, false, false, false), 0.f);
	// In plain view, close and straight ahead, it takes about NoticeSeconds.
	TestEqual(TEXT("plain view"), 1.f / SGBotMath::NoticeRate(Tuning, 0.f, 0.f, false, false, false), Tuning.NoticeSeconds, 1e-3f);

	// Bursts shorten with range.
	int32 NearMin = 0, NearMax = 0, FarMin = 0, FarMax = 0;
	SGBotMath::BurstShots(300.f, NearMin, NearMax);
	SGBotMath::BurstShots(6000.f, FarMin, FarMax);
	TestTrue(TEXT("burst ranges are ordered"), NearMin <= NearMax && FarMin <= FarMax && FarMin >= 1);
	TestTrue(TEXT("long bursts close, taps far"), NearMin > FarMax);
	{
		// Each band starts at its lower distance: 800, 2000 and 4000 belong to the longer-range band.
		const auto Burst = [](float DistanceCm) { int32 Min = 0, Max = 0; SGBotMath::BurstShots(DistanceCm, Min, Max); return FIntPoint(Min, Max); };
		TestEqual(TEXT("just under 8 m"), Burst(799.f), FIntPoint(8, 14));
		TestEqual(TEXT("at 8 m"), Burst(800.f), FIntPoint(4, 8));
		TestEqual(TEXT("just under 20 m"), Burst(1999.f), FIntPoint(4, 8));
		TestEqual(TEXT("at 20 m"), Burst(2000.f), FIntPoint(3, 5));
		TestEqual(TEXT("just under 40 m"), Burst(3999.f), FIntPoint(3, 5));
		TestEqual(TEXT("at 40 m"), Burst(4000.f), FIntPoint(1, 3));
	}

	// The fire cone narrows with range but never below a degree.
	TestTrue(TEXT("cone narrows"), SGBotMath::FireConeDeg(500.f) > SGBotMath::FireConeDeg(3000.f));
	TestEqual(TEXT("cone floor"), SGBotMath::FireConeDeg(9000.f), 1.f, 1e-6f);
	TestEqual(TEXT("cone cap"), SGBotMath::FireConeDeg(100.f), 8.f, 1e-6f);
	TestEqual(TEXT("cone at no distance"), SGBotMath::FireConeDeg(0.f), 8.f, 1e-6f);
	TestEqual(TEXT("cone is a 45 cm half-width"), SGBotMath::FireConeDeg(1000.f), FMath::RadiansToDegrees(FMath::Atan(0.045f)), 1e-4f);

	// Footsteps: creeping is silent, walking carries, sprinting carries further.
	TestEqual(TEXT("creeping"), SGBotMath::FootstepRadius(Tuning, 270.f, 450.f), 0.f);
	TestEqual(TEXT("walking"), SGBotMath::FootstepRadius(Tuning, 450.f, 450.f), Tuning.FootstepHearingCm);
	TestEqual(TEXT("sprinting"), SGBotMath::FootstepRadius(Tuning, 680.f, 450.f), Tuning.SprintHearingCm);
	// The thresholds themselves: exactly three quarters of a walk is heard, exactly 1.15 times is still a walk.
	TestEqual(TEXT("exactly 0.75x"), SGBotMath::FootstepRadius(Tuning, 400.f * 0.75f, 400.f), Tuning.FootstepHearingCm);
	TestEqual(TEXT("just under 0.75x"), SGBotMath::FootstepRadius(Tuning, 299.f, 400.f), 0.f);
	TestEqual(TEXT("exactly 1.15x"), SGBotMath::FootstepRadius(Tuning, 400.f * 1.15f, 400.f), Tuning.FootstepHearingCm);
	TestEqual(TEXT("just over 1.15x"), SGBotMath::FootstepRadius(Tuning, 461.f, 400.f), Tuning.SprintHearingCm);
	// Through a wall, half as far.
	TestEqual(TEXT("walking behind a wall"), SGBotMath::FootstepRadius(Tuning, 450.f, 450.f, true), Tuning.FootstepHearingCm * 0.5f);
	TestEqual(TEXT("sprinting behind a wall"), SGBotMath::FootstepRadius(Tuning, 680.f, 450.f, true), Tuning.SprintHearingCm * 0.5f);
	TestEqual(TEXT("creeping behind a wall"), SGBotMath::FootstepRadius(Tuning, 270.f, 450.f, true), 0.f);

	// Distance to a segment, and how far along it.
	double Along = 0.0;
	TestEqual(TEXT("beside the middle"), SGBotMath::DistanceToSegment(FVector(500, 30, 0), FVector::ZeroVector, FVector(1000, 0, 0), &Along), 30.0, 1e-6);
	TestEqual(TEXT("along"), Along, 500.0, 1e-6);
	TestEqual(TEXT("past the end"), SGBotMath::DistanceToSegment(FVector(1100, 0, 0), FVector::ZeroVector, FVector(1000, 0, 0), &Along), 100.0, 1e-6);
	TestEqual(TEXT("along, past the end"), Along, 1000.0, 1e-6);
	TestEqual(TEXT("before the start"), SGBotMath::DistanceToSegment(FVector(-40, 0, 0), FVector::ZeroVector, FVector(1000, 0, 0), &Along), 40.0, 1e-6);
	TestEqual(TEXT("along, before the start"), Along, 0.0, 1e-6);
	Along = -1.0;
	TestEqual(TEXT("zero-length segment, with along"), SGBotMath::DistanceToSegment(FVector(3, 4, 0), FVector::ZeroVector, FVector::ZeroVector, &Along), 5.0, 1e-6);
	TestEqual(TEXT("along a zero-length segment"), Along, 0.0, 1e-6);
	TestEqual(TEXT("zero-length segment"), SGBotMath::DistanceToSegment(FVector(0, 0, 7), FVector::ZeroVector, FVector::ZeroVector), 7.0, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSGBotProfilesTest, "Stormglass.Bots.Profiles",
	EAutomationTestFlags::EngineFilter | EAutomationTestFlags_ApplicationContextMask)

bool FSGBotProfilesTest::RunTest(const FString& Parameters)
{
	// The three profiles as the game loads them. A mistyped key would silently leave the header's
	// default, so every key in each file must name a real field, and the files must differ the way
	// the names say: a Recruit worse than a Regular, a Regular worse than a Veteran.
	const TCHAR* Names[] = { TEXT("Recruit"), TEXT("Regular"), TEXT("Veteran") };
	FSGBotTuning Profiles[3];
	for (int32 Index = 0; Index < 3; ++Index)
	{
		TestTrue(FString::Printf(TEXT("%s loads"), Names[Index]), SGTuning::Load(FString::Printf(TEXT("Bots/%s.json"), Names[Index]), Profiles[Index]));

		FString Text;
		const FString Path = FPaths::ProjectContentDir() / TEXT("Data/Tuning/Bots") / FString(Names[Index]) + TEXT(".json");
		TSharedPtr<FJsonObject> Json;
		if (!TestTrue(FString::Printf(TEXT("%s is readable"), *Path), FFileHelper::LoadFileToString(Text, *Path))
			|| !TestTrue(FString::Printf(TEXT("%s is JSON"), Names[Index]), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) && Json.IsValid()))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s sets something"), Names[Index]), Json->Values.Num() > 10);
		for (const auto& Pair : Json->Values)
		{
			const FString Key(Pair.Key);
			TestNotNull(FString::Printf(TEXT("%s: \"%s\" is a field of FSGBotTuning"), Names[Index], *Key), FSGBotTuning::StaticStruct()->FindPropertyByName(FName(*Key)));
		}
	}
	const FSGBotTuning& Recruit = Profiles[0];
	const FSGBotTuning& Regular = Profiles[1];
	const FSGBotTuning& Veteran = Profiles[2];

	// Regular is the header's defaults, so tests that say "a Regular" and use a default-made struct mean it.
	const FSGBotTuning Defaults;
	TestTrue(TEXT("Regular.json matches the header defaults"), FSGBotTuning::StaticStruct()->CompareScriptStruct(&Regular, &Defaults, 0));

	const auto Ordered = [this](const TCHAR* What, float RecruitValue, float RegularValue, float VeteranValue, bool bRising)
	{
		TestTrue(FString::Printf(TEXT("%s: Recruit %s Regular (%g, %g)"), What, bRising ? TEXT("<") : TEXT(">"), RecruitValue, RegularValue), bRising ? RecruitValue < RegularValue : RecruitValue > RegularValue);
		TestTrue(FString::Printf(TEXT("%s: Regular %s Veteran (%g, %g)"), What, bRising ? TEXT("<") : TEXT(">"), RegularValue, VeteranValue), bRising ? RegularValue < VeteranValue : RegularValue > VeteranValue);
	};
	// Slower and worse for a Recruit.
	Ordered(TEXT("NoticeSeconds"), Recruit.NoticeSeconds, Regular.NoticeSeconds, Veteran.NoticeSeconds, false);
	Ordered(TEXT("ReactionSeconds"), Recruit.ReactionSeconds, Regular.ReactionSeconds, Veteran.ReactionSeconds, false);
	Ordered(TEXT("AimErrorDeg"), Recruit.AimErrorDeg, Regular.AimErrorDeg, Veteran.AimErrorDeg, false);
	Ordered(TEXT("AimSmoothingSeconds"), Recruit.AimSmoothingSeconds, Regular.AimSmoothingSeconds, Veteran.AimSmoothingSeconds, false);
	// Sharper and better for a Veteran.
	Ordered(TEXT("SightHalfAngleDeg"), Recruit.SightHalfAngleDeg, Regular.SightHalfAngleDeg, Veteran.SightHalfAngleDeg, true);
	Ordered(TEXT("FootstepHearingCm"), Recruit.FootstepHearingCm, Regular.FootstepHearingCm, Veteran.FootstepHearingCm, true);
	Ordered(TEXT("SprintHearingCm"), Recruit.SprintHearingCm, Regular.SprintHearingCm, Veteran.SprintHearingCm, true);
	Ordered(TEXT("TurnSpeedDegPerSec"), Recruit.TurnSpeedDegPerSec, Regular.TurnSpeedDegPerSec, Veteran.TurnSpeedDegPerSec, true);
	Ordered(TEXT("TrackingLead"), Recruit.TrackingLead, Regular.TrackingLead, Veteran.TrackingLead, true);
	Ordered(TEXT("RecoilControl"), Recruit.RecoilControl, Regular.RecoilControl, Veteran.RecoilControl, true);
	Ordered(TEXT("HeadshotChance"), Recruit.HeadshotChance, Regular.HeadshotChance, Veteran.HeadshotChance, true);
	Ordered(TEXT("CoverSeeking"), Recruit.CoverSeeking, Regular.CoverSeeking, Veteran.CoverSeeking, true);

	// Sanity on every profile: the numbers the rules divide by or treat as shares.
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FSGBotTuning& P = Profiles[Index];
		TestTrue(FString::Printf(TEXT("%s: shares are shares"), Names[Index]), P.TrackingLead >= 0.f && P.TrackingLead <= 1.f && P.RecoilControl > 0.f && P.RecoilControl <= 1.f
			&& P.HeadshotChance >= 0.f && P.HeadshotChance <= 1.f && P.CoverSeeking >= 0.f && P.CoverSeeking <= 1.f && P.CoverHealthFraction >= 0.f && P.CoverHealthFraction <= 1.f);
		TestTrue(FString::Printf(TEXT("%s: a forward view cone"), Names[Index]), P.SightHalfAngleDeg >= 30.f && P.SightHalfAngleDeg <= 75.f);
		TestTrue(FString::Printf(TEXT("%s: sprint heard further than a walk"), Names[Index]), P.SprintHearingCm > P.FootstepHearingCm && P.GunshotHearingCm > P.SprintHearingCm);
		TestTrue(FString::Printf(TEXT("%s: ranges in order"), Names[Index]), P.AdsRangeCm < P.PushRangeCm && P.PushRangeCm < P.SightRangeCm && P.FightCoverRadiusCm <= P.CoverSearchRadiusCm);
		TestTrue(FString::Printf(TEXT("%s: min before max"), Names[Index]), P.HoldSecondsMin <= P.HoldSecondsMax && P.PeekSecondsMin <= P.PeekSecondsMax && P.BurstPauseNear <= P.BurstPauseFar);
	}
	return true;
}

#endif
