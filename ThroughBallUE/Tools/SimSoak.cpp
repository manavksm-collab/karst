// Soak test for the engine-free match simulation. Builds without Unreal:
//   g++ -std=c++17 -O2 -I Source/ThroughBall/Public Tools/SimSoak.cpp Source/ThroughBall/Private/FootballSim.cpp -o simsoak
//   ./simsoak [matches]
// Plays AI-vs-AI matches plus matches driven by random "human" input and fails on NaN,
// players or ball escaping the world, or a set piece that never gets taken.
#include "FootballSim.h"
#include <cstdio>
#include <cstdlib>
#include <random>

using namespace TB;

static bool Finite(float v) { return std::isfinite(v); }

int main(int argc, char** argv)
{
	const int matches = argc > 1 ? std::atoi(argv[1]) : 6;
	const unsigned seed = argc > 2 ? (unsigned)std::atoi(argv[2]) : 1000;
	int fails = 0;
	std::mt19937 r(seed);
	std::uniform_real_distribution<float> U(0, 1);
	for (int m = 0; m < matches; m++)
	{
		auto* sim = new Sim();
		sim->SetSeed(seed + m);
		const bool human = m % 2 == 1;
		sim->ResetMatch(!human, m % 3, 240);
		Input in; float hold = 0, lockFor = 0; int steps = 0, replays = 0, halfs = 0;
		bool wasReplay = false;
		while (steps < 60 * 60 * 12)
		{
			if (human)
			{
				// random stick, buttons held for a while then released, so gauges fill and fire
				hold -= STEP;
				if (hold <= 0)
				{
					hold = .2f + U(r) * .8f;
					float a = U(r) * 6.283f; in.mx = std::cos(a) * (U(r) < .8f); in.my = std::sin(a) * (U(r) < .8f);
					in.pass = U(r) < .25f; in.shoot = U(r) < .12f; in.thru = U(r) < .1f; in.lob = U(r) < .08f;
					in.sprint = U(r) < .5f; in.sw = U(r) < .1f; in.shield = U(r) < .1f;
					// aim at the goal more often when close
					if (sim->ctrl && sim->ball.owner == sim->ctrl && sim->ctrl->x > 80 && U(r) < .5f) { in.mx = 1; in.my = 0; in.shoot = true; }
				}
				if (sim->state == State::HalfTime) { sim->StartSecondHalf(); halfs++; }
			}
			sim->Step(in, STEP);
			sim->TakeEvents();
			steps++;
			if (sim->state == State::Replay && !wasReplay) replays++;
			wasReplay = sim->state == State::Replay;
			bool bad = !Finite(sim->ball.x) || !Finite(sim->ball.y) || !Finite(sim->ball.z) || sim->ball.z < -.01f || sim->ball.z > 60;
			for (const Player& p : sim->players) bad |= !Finite(p.x) || !Finite(p.y) || !Finite(p.face) || p.x < -3.01f || p.x > PW + 3.01f;
			if (bad) { std::printf("match %d: bad state at step %d\n", m, steps); fails++; break; }
			lockFor = sim->lock >= 0 && sim->state == State::Play ? lockFor + STEP : 0;
			if (lockFor > (human && sim->lock == 0 ? 30 : 10)) { std::printf("match %d: set piece stuck (type %d team %d owner %d/%d ctrl %d/%d gauge %d lockT? stateT %.1f) at step %d\n", m, (int)sim->lockType, sim->lock, sim->ball.owner ? sim->ball.owner->team : -1, sim->ball.owner ? sim->ball.owner->idx : -1, sim->ctrl ? sim->ctrl->team : -1, sim->ctrl ? sim->ctrl->idx : -1, (int)sim->gauge.active, sim->stateT, steps); fails++; break; }
			if (sim->state == State::FullTime) break;
			if (!human && sim->half == 2 && sim->clock > 5350) break; // autoplay restarts itself at full time
		}
		const TeamStats& a = sim->st[0]; const TeamStats& b = sim->st[1];
		std::printf("match %d %-6s diff %d  %d-%d  shots %d/%d (on %d/%d) passes %d/%d corners %d/%d fouls %d/%d offsides %d/%d replays %d  %s\n",
			m, human ? "human" : "ai", m % 3, sim->teams[0].score, sim->teams[1].score, a.shots, b.shots, a.onT, b.onT, a.passes, b.passes,
			a.corners, b.corners, a.fouls, b.fouls, a.offsides, b.offsides, replays, sim->ScorersLine().c_str());
		delete sim;
	}
	std::printf(fails ? "FAILED (%d)\n" : "OK\n", fails);
	return fails ? 1 : 0;
}
