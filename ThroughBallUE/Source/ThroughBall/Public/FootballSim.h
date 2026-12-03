// Through Ball match simulation.
// Plain C++ (no engine types) so the rules, physics and AI compile and can be soak-tested
// outside Unreal (see Tools/SimSoak.cpp). Units are metres and seconds on a 105 x 68 pitch:
// x runs from the left goal line to the right one, y from the far touchline (0) to the near
// touchline (68), z is height. The Unreal side converts to centimetres (see AFootballMatch).
#pragma once

#include <cmath>
#include <random>
#include <string>
#include <vector>

namespace TB
{
constexpr float PW = 105.f, PH = 68.f, CY = 34.f, GW = 7.32f, GH = 2.44f, G = 9.81f;
constexpr float KG = .85f;  // ground rolling drag (1/s)
constexpr float KA = .1f;   // air drag (1/s)
constexpr float STEP = 1.f / 60.f;
constexpr float RUN = 5.7f, SPRINT = 8.f, SHIELD_SPD = 3.3f;
constexpr float kPi = 3.14159265358979f;

enum class Act { None, Pass, Shoot, Thru, Lob };
enum class LockType { None, Kickoff, Throw, Corner, GoalKick, Free, Penalty };
enum class State { Intro, Play, Goal, Replay, HalfTime, FullTime };
enum class DefMode { None, Press, Contain };
enum class PassKind { Ground, Through, Lob };

// One frame of controller state. Stick: +x towards the right goal, +y towards the near touchline.
struct Input
{
	float mx = 0, my = 0;
	bool pass = false, shoot = false, thru = false, lob = false, sprint = false, sw = false, shield = false;
	bool Get(Act a) const { return a == Act::Pass ? pass : a == Act::Shoot ? shoot : a == Act::Thru ? thru : a == Act::Lob ? lob : false; }
};

struct Difficulty { float spd, steal, think, passErr, shotErr, gk, press; };
extern const Difficulty DIFFS[3];

struct Player
{
	int team = 0, idx = 0, num = 0, cards = 0;
	const char* name = "";
	const char* role = "";
	float x = 0, y = 0, vx = 0, vy = 0, face = 0, phase = 0;
	float kickCool = 0, slideT = 0, recT = 0, stealCool = 0, stam = 1, aiT = 0, recvT = 0, runT = 0;
	float rx = 0, ry = 0, holdT = 0, dive = 0, diveDir = 0, kx = 0, ky = 0;
	float kickAnim = 0, jump = 0, feintT = 0, celebrate = 0, faceTo = 0;
	bool sprinting = false, shield = false, slideWon = false, slideFromBehind = false;
	DefMode mode = DefMode::None;
	float Speed() const { return std::hypot(vx, vy); }
};

struct Ball
{
	float x = PW / 2, y = CY, z = 0, vx = 0, vy = 0, vz = 0, protect = 0, spin = 0;
	Player* owner = nullptr;
	Player* last = nullptr;
	int lastTeam = 0;
	bool shot = false, gkBeat = false, onTarget = false;
	std::vector<Player*> offside; // players in an offside position when the last pass was played
};

struct TeamInfo
{
	const char* name; const char* shortName; int dir; int score;
	unsigned shirt, shorts, gk; // 0xRRGGBB
	const char* names[11];
};

struct TeamStats { float poss = 0; int shots = 0, onT = 0, fouls = 0, corners = 0, offsides = 0, passes = 0; };

// Things the presentation layer reacts to (sound, camera shake).
struct Event
{
	enum class Type { Kick, Whistle, Roar, Shake };
	Type type;
	float value;
};

struct Toast { std::string text; float t; };
struct Banner { bool active = false; std::string big, small; int team = 0; float t = 0; };
struct Scorer { int team; std::string text; };

// One rendered moment: the live state or a replay frame.
struct View
{
	struct P { float x, y, face, phase, spd, slideT, diveDir, kickAnim, jump; bool celebrate; };
	P p[22];
	float bx, by, bz, spin, bdir;
};

struct Gauge { bool active = false; Act kind = Act::None; float power = 0; };
struct Queued { bool active = false; Act kind = Act::None; float power = 0, dx = 0, dy = 0, lat = 0, t = 0; };

class Sim
{
public:
	Sim();
	Sim(const Sim&) = delete;
	Sim& operator=(const Sim&) = delete;

	// --- control ---
	void ResetMatch(bool autoplay, int difficulty, float realSecondsPerMatch);
	void StartIntro() { state = State::Intro; stateT = 0; }
	void StartSecondHalf();               // call after the half-time screen
	void Step(const Input& input, float dt); // dt should be STEP; the caller runs a fixed-step loop
	void GetView(View& out) const;        // live or replay, whichever is active
	std::vector<Event> TakeEvents() { std::vector<Event> e; e.swap(events); return e; }
	std::string ClockText() const;
	std::string ScorersLine() const;
	void SetSeed(unsigned s) { rng.seed(s); }

	// --- state read by the renderer and HUD ---
	Player players[22];
	Ball ball;
	TeamInfo teams[2];
	TeamStats st[2];
	State state = State::Play;
	LockType lockType = LockType::None;
	int lock = -1;               // team taking a set piece, -1 while the ball is live
	Player* ctrl = nullptr;      // the player the human controls (team 0)
	Player* passTarget = nullptr;
	Gauge gauge;
	bool autoplay = true;
	float clock = 0;             // match seconds, 0..5400
	float stateT = 0, simTime = 0, shake = 0, crowd = .1f;
	int half = 1, diff = 1;
	std::vector<Toast> toasts;
	std::vector<Scorer> scorers;
	Banner banner;
	bool InReplay() const { return state == State::Replay; }

private:
	struct V2 { float x, y; };
	struct Pick { Player* r = nullptr; float s = 0; };

	Difficulty ai;
	float len = 360;
	float lockT = 0;
	Player* taker = nullptr;
	Queued queue;
	int kickTeam = 0;
	float switchT = 0;
	int prevOwnerTeam = -2;
	bool dbl = false;
	float lineA[2] = { 0, 0 };
	Input in, prev;
	std::vector<Event> events;
	std::mt19937 rng;

	// replay recorder: 30 Hz ring buffer of views
	static constexpr int REC_N = 300;
	std::vector<View> rec;
	int recCount = 0, recTick = 0, replayFrom = 0;
	float replayPos = 0, replayEnd = 0;

	float Rnd() { return std::uniform_real_distribution<float>(0.f, 1.f)(rng); }
	float Gauss() { return (Rnd() + Rnd() + Rnd() - 1.5f) * 2.f; }
	bool Pressed(Act a) const { return in.Get(a) && !prev.Get(a); }
	bool Released(Act a) const { return !in.Get(a) && prev.Get(a); }
	bool AnyPressed() const;
	void AddToast(const std::string& s);
	void Emit(Event::Type ty, float v) { events.push_back({ ty, v }); }

	int PossTeam() const { return ball.owner ? ball.owner->team : -1; }
	float GoalX(int tm) const { return teams[tm].dir == 1 ? PW : 0; }
	float OwnGoalX(int tm) const { return teams[tm].dir == 1 ? 0 : PW; }
	static float Dist(const Player& a, const Player& b) { return std::hypot(a.x - b.x, a.y - b.y); }
	float DistBall(const Player& p) const { return std::hypot(p.x - ball.x, p.y - ball.y); }
	float NearestOppDist(const Player& p) const;
	float Openness(const Player& t) const;
	float LanePenalty(const Player& a, const Player& b) const;
	V2 InterceptPoint(const Player& p, float spd, float* time = nullptr) const;
	bool InBoxOf(int tm, float x, float y) const { return std::fabs(x - OwnGoalX(tm)) < 16.5f && std::fabs(y - CY) < 20.16f; }
	void ComputeLines();
	bool IsOffside(const Player& t) const;
	float OnsideX(const Player& p, float x) const;
	float SpdOf(const Player& p) const { return (p.team == 1 || autoplay) ? ai.spd : 1.f; }
	bool UserTeam(const Player& p) const { return p.team == 0 && !autoplay; }
	Player* Find(int team, int idx) { return &players[team * 11 + idx]; }

	void Kick(Player& p, float vx, float vy, float vz, Player* recv, bool isPass);
	bool PickReceiver(Player& p, float dx, float dy, PassKind kind, float power, bool usePower, Pick& out);
	void DoPass(Player& p, float dx, float dy, PassKind kind, Player* forced, float power = .35f);
	void DoShoot(Player& p, float power, float lat, bool header = false);
	void StartSlide(Player& p, float dx, float dy);

	void Restart(LockType type, int team, float x, float y, Player* tk = nullptr);
	void Kickoff(int team);
	void Foul(Player& off, Player& vic);
	void OffsideCall(Player& p);
	void GoalScored(int team);
	void CheckLines(float px);
	void HalfTime();
	void EndMatch();

	V2 HomePos(const Player& p) const;
	static V2 Seek(const Player& p, float tx, float ty, float spd, float arrive = 2.f);
	void AiSetPiece(Player& p);
	bool SpaceAhead(const Player& p, int dir) const;
	V2 AiCarrier(Player& p, float dt);
	V2 OffBall(Player& p, Player* chaser);
	V2 GkUpdate(Player& p, float dt);
	void ExecAction(Player& p, Act kind, float power, float dx, float dy, float lat);
	V2 UserControl(Player& p, float dt);
	Player* NearestToBall(int team, float* time = nullptr);
	void AutoSwitch(float dt);

	void MovePlayer(Player& p, V2 des, float dt);
	void BallUpdate(float dt);
	void Possession(float dt);
	void Separate();
	void Record();
	void StartReplay();
	void Live(View& out) const;
};
} // namespace TB
