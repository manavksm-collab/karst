// Port of the Through Ball browser game's simulation (football/through-ball.html).
// Keep the two in step: same constants, same AI rules, same order of updates.
#include "FootballSim.h"

#include <algorithm>
#include <cstdio>

namespace TB
{
const Difficulty DIFFS[3] = {
	{ .9f, 1.0f, .55f, 2.0f, 1.35f, .74f, .8f },
	{ .97f, 1.55f, .4f, 1.2f, 1.05f, .86f, 1.f },
	{ 1.03f, 2.2f, .27f, .75f, .9f, .95f, 1.2f },
};

namespace
{
struct Slot { float x, y; const char* role; };
// 4-4-2; x from own goal (0) to the opponent's goal (1)
const Slot F[11] = {
	{ .03f, .5f, "GK" }, { .2f, .13f, "LB" }, { .17f, .37f, "CB" }, { .17f, .63f, "CB" }, { .2f, .87f, "RB" },
	{ .42f, .15f, "LM" }, { .36f, .4f, "CM" }, { .36f, .6f, "CM" }, { .42f, .85f, "RM" }, { .56f, .42f, "ST" }, { .56f, .58f, "ST" },
};
const int NUMS[11] = { 1, 3, 5, 4, 2, 11, 8, 6, 7, 9, 10 };
const float CORNER_ATT[8][2] = { { 6, -5 }, { 7, 1 }, { 9, 5 }, { 11, -2 }, { 13, 3 }, { 8, -9 }, { 15, -6 }, { 18, 0 } };
const float CORNER_DEF[8][2] = { { 2, -3 }, { 2, 3 }, { 6, -4 }, { 6, 4 }, { 9, 0 }, { 11, -6 }, { 11, 6 }, { 16, 0 } };
const int CORNER_ATT_IDS[8] = { 2, 3, 5, 6, 7, 8, 9, 10 };
const int CORNER_DEF_IDS[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };

inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float hyp(float a, float b) { return std::hypot(a, b); }
inline float hyp3(float a, float b, float c) { return std::sqrt(a * a + b * b + c * c); }
inline float sgn(float v) { return v > 0 ? 1.f : v < 0 ? -1.f : 0.f; }
float AngTo(float a, float b, float step)
{
	float d = b - a;
	while (d > kPi) d -= 2 * kPi;
	while (d < -kPi) d += 2 * kPi;
	return a + clampf(d, -step, step);
}
} // namespace

Sim::Sim() : ai(DIFFS[1]), rng(12345)
{
	teams[0] = { "Harbor FC", "HAR", 1, 0, 0x1f4fc7, 0xf1f1ec, 0xe4cb2b,
		{ "Okafor", "Brandt", "Sato", "Lindqvist", "Mensah", "Carvalho", "Ruiz", "Novak", "Haddad", "Kowal", "Ferreira" } };
	teams[1] = { "Ridge Athletic", "RDG", -1, 0, 0xc8322b, 0x161616, 0x1fae8a,
		{ "Albescu", "Moreau", "Tanaka", "Adeyemi", "Vidal", "Kraus", "Iqbal", "Rossi", "Mbeki", "Larsen", "Quintero" } };
	for (int tm = 0; tm < 2; tm++)
		for (int i = 0; i < 11; i++)
		{
			Player& p = players[tm * 11 + i];
			p.team = tm; p.idx = i; p.num = NUMS[i]; p.name = teams[tm].names[i]; p.role = F[i].role;
			p.phase = Rnd() * 6; p.aiT = Rnd() * .4f;
		}
	rec.resize(REC_N);
	ResetMatch(true, 1, 360);
}

// ---------------------------------------------------------------- helpers
bool Sim::AnyPressed() const
{
	return Pressed(Act::Pass) || Pressed(Act::Shoot) || Pressed(Act::Thru) || Pressed(Act::Lob) || (in.sw && !prev.sw);
}

void Sim::AddToast(const std::string& s)
{
	toasts.push_back({ s, 0 });
	if (toasts.size() > 3) toasts.erase(toasts.begin());
}

float Sim::NearestOppDist(const Player& p) const
{
	float bd = 1e9f;
	for (const Player& q : players) if (q.team != p.team) bd = std::min(bd, Dist(p, q));
	return bd;
}

float Sim::Openness(const Player& t) const { return NearestOppDist(t); }

float Sim::LanePenalty(const Player& a, const Player& b) const
{
	float pen = 0, dx = b.x - a.x, dy = b.y - a.y, L2 = dx * dx + dy * dy;
	if (L2 == 0) L2 = 1;
	for (const Player& q : players)
	{
		if (q.team == a.team) continue;
		const float t = clampf(((q.x - a.x) * dx + (q.y - a.y) * dy) / L2, 0, 1);
		if (t <= .05f || t >= .97f) continue;
		const float d = hyp(a.x + dx * t - q.x, a.y + dy * t - q.y);
		if (d < 2.2f) pen += (2.2f - d) / 2.2f;
	}
	return pen;
}

Sim::V2 Sim::InterceptPoint(const Player& p, float spd, float* time) const
{
	const float k = ball.z > .3f ? KA : KG;
	for (int i = 0; i <= 30; i++)
	{
		const float t = i * .1f, f = (1 - std::exp(-k * t)) / k, bx = ball.x + ball.vx * f, by = ball.y + ball.vy * f;
		if (hyp(bx - p.x, by - p.y) <= spd * t + .6f) { if (time) *time = t; return { bx, by }; }
	}
	const float f = (1 - std::exp(-k * 3)) / k, bx = ball.x + ball.vx * f, by = ball.y + ball.vy * f;
	if (time) *time = 3 + hyp(bx - p.x, by - p.y) / spd;
	return { bx, by };
}

// Offside uses "attack coordinates" a = x * dir. lineA[t] is the second-last opponent.
void Sim::ComputeLines()
{
	for (int t = 0; t < 2; t++)
	{
		const int d = teams[t].dir;
		float as[11]; int n = 0;
		for (const Player& p : players) if (p.team != t) as[n++] = p.x * d;
		std::sort(as, as + n, [](float a, float b) { return a > b; });
		lineA[t] = as[1];
	}
}

bool Sim::IsOffside(const Player& t) const
{
	const int d = teams[t.team].dir; const float a = t.x * d;
	return a > (PW / 2) * d && a > ball.x * d + .3f && a > lineA[t.team] + .3f;
}

float Sim::OnsideX(const Player& p, float x) const
{
	const int d = teams[p.team].dir;
	const float lim = std::max({ lineA[p.team] - .7f, ball.x * d, (PW / 2) * d });
	return std::min(x * d, lim) * d;
}

// ---------------------------------------------------------------- kicking
void Sim::Kick(Player& p, float vx, float vy, float vz, Player* recv, bool isPass)
{
	const LockType lt = lock >= 0 ? lockType : LockType::None;
	ball.offside.clear();
	if (isPass && lt != LockType::Throw && lt != LockType::Corner && lt != LockType::GoalKick)
		for (Player& t : players) if (t.team == p.team && &t != &p && IsOffside(t)) ball.offside.push_back(&t);
	ball.owner = nullptr; ball.vx = vx; ball.vy = vy; ball.vz = vz; ball.z = std::max(ball.z, .02f);
	ball.last = &p; ball.lastTeam = p.team; ball.shot = false; ball.gkBeat = false; ball.onTarget = false;
	p.kickCool = .3f; p.holdT = 0; p.kickAnim = .32f;
	if (lock >= 0) { lock = -1; taker = nullptr; }
	if (recv) { recv->recvT = 2.4f; if (UserTeam(*recv)) ctrl = recv; }
	passTarget = recv;
	if (isPass) st[p.team].passes++;
	Emit(Event::Type::Kick, hyp3(vx, vy, vz));
}

bool Sim::PickReceiver(Player& p, float dx, float dy, PassKind kind, float power, bool usePower, Pick& out)
{
	Player* best = nullptr; float bs = -1e9f; const int dir = teams[p.team].dir;
	const float pref = kind == PassKind::Lob ? 14 + power * 40 : kind == PassKind::Through ? 10 + power * 30 : 5 + power * 34;
	for (Player& t : players)
	{
		if (t.team != p.team || &t == &p) continue;
		const float ox = t.x - p.x, oy = t.y - p.y, d = hyp(ox, oy);
		if (d < 3) continue;
		float s = 0;
		if (dx != 0 || dy != 0) { const float c = (ox * dx + oy * dy) / d; if (c < .5f) continue; s += c * 3.4f - d * .02f; }
		else { s += (ox * dir) * .05f - std::fabs(d - 16) * .035f; if (kind == PassKind::Lob) s += d * .03f; }
		if (usePower) s -= std::fabs(d - pref) * .045f;
		s += std::min(Openness(t), 8.f) * .09f;
		s -= LanePenalty(p, t) * (kind == PassKind::Lob ? .25f : 1.3f);
		if (t.idx == 0) s -= 2.5f;
		if (IsOffside(t) && kind != PassKind::Through) s -= 3;
		if (s > bs) { bs = s; best = &t; }
	}
	out.r = best; out.s = bs;
	return best != nullptr;
}

void Sim::DoPass(Player& p, float dx, float dy, PassKind kind, Player* forced, float power)
{
	Pick pick;
	if (forced) pick.r = forced; else PickReceiver(p, dx, dy, kind, power, true, pick);
	Player* r = pick.r; const int dir = teams[p.team].dir;
	float tx, ty;
	if (r)
	{
		if (kind == PassKind::Through)
		{
			float lx = dir * .85f + dx * .5f, ly = dy * .5f + (r->y < CY ? .1f : -.1f);
			const float l = hyp(lx, ly); lx /= l; ly /= l;
			const float lead = 4 + power * 12;
			tx = clampf(r->x + lx * lead + r->vx * .3f, 2, PW - 2); ty = clampf(r->y + ly * lead + r->vy * .3f, 2, PH - 2);
			r->rx = tx; r->ry = ty; r->runT = 2.8f;
		}
		else { tx = r->x + r->vx * .45f; ty = r->y + r->vy * .45f; }
	}
	else
	{
		if (dx == 0 && dy == 0) { dx = std::cos(p.face); dy = std::sin(p.face); }
		const float L = kind == PassKind::Lob ? 14 + power * 36 : kind == PassKind::Through ? 12 + power * 20 : 8 + power * 22;
		tx = p.x + dx * L; ty = p.y + dy * L;
	}
	float d = hyp(tx - p.x, ty - p.y); if (d == 0) d = 1;
	const float err = ((p.team == 1 || autoplay) ? ai.passErr : .55f) * (kind == PassKind::Lob ? 1.6f : 1) * d / 22 * (p.recT > 0 ? 2 : 1);
	tx += Gauss() * err; ty += Gauss() * err;
	d = hyp(tx - p.x, ty - p.y); if (d == 0) d = 1;
	const float ux = (tx - p.x) / d, uy = (ty - p.y) / d;
	if (kind == PassKind::Lob) { const float vh = clampf(9 + d * .38f, 10, 26), T = d * .86f / vh; Kick(p, ux * vh, uy * vh, G * T / 2, r, true); }
	else if (kind == PassKind::Through) { const float v = clampf(d * KG + 3, 9, 29); Kick(p, ux * v, uy * v, 0, r, true); }
	else { const float v = clampf(d * KG + 4.5f, 8, 29); Kick(p, ux * v, uy * v, 0, r, true); }
}

void Sim::DoShoot(Player& p, float power, float lat, bool header)
{
	const float gx = GoalX(p.team);
	float gy = CY + clampf(lat, -1, 1) * (GW / 2 - .35f);
	const float d0 = hyp(gx - p.x, gy - p.y);
	const float pr = NearestOppDist(p);
	float err = .3f + d0 * .028f + (pr < 2 ? .6f : 0) + (power > .85f ? (power - .85f) * 5 : 0) + (p.recT > 0 ? 1 : 0);
	err *= (p.team == 1 || autoplay) ? ai.shotErr : .85f;
	gy += Gauss() * err;
	const float d = hyp(gx - p.x, gy - p.y);
	const float s = header ? 12 + power * 6 : 16 + power * 14;
	const float T = d / s * 1.07f;
	const float h = header ? .4f + Rnd() * 1.6f : .2f + power * 1.05f + (power > .82f ? (power - .82f) * 10 : 0) + std::fabs(Gauss()) * err * .25f;
	const float vz = (h - ball.z + .5f * G * T * T) / T;
	Kick(p, (gx - p.x) / d * s, (gy - p.y) / d * s, vz, nullptr, false);
	ball.shot = true; ball.onTarget = std::fabs(gy - CY) < GW / 2 && h < GH;
	st[p.team].shots++; if (ball.onTarget) st[p.team].onT++;
	shake = std::max(shake, .2f + power * .2f); Emit(Event::Type::Roar, .32f);
}

void Sim::StartSlide(Player& p, float dx, float dy)
{
	if (dx == 0 && dy == 0) { dx = ball.x - p.x; dy = ball.y - p.y; }
	float l = hyp(dx, dy); if (l == 0) l = 1; dx /= l; dy /= l;
	p.slideT = .5f; p.vx = dx * 10; p.vy = dy * 10; p.face = std::atan2(dy, dx); p.slideWon = false;
	const Player* o = ball.owner;
	p.slideFromBehind = o && o->team != p.team && (std::cos(o->face) * dx + std::sin(o->face) * dy) > .5f;
}

// ---------------------------------------------------------------- restarts
void Sim::Restart(LockType type, int team, float x, float y, Player* tk)
{
	lock = team; lockT = 0; lockType = type; queue.active = false; gauge.active = false; passTarget = nullptr;
	ball.x = x; ball.y = y; ball.z = 0; ball.vx = ball.vy = ball.vz = 0; ball.shot = false; ball.offside.clear();
	if (!tk)
	{
		if (type == LockType::GoalKick) tk = Find(team, 0);
		else
		{
			float bd = 1e9f;
			for (Player& p : players) if (p.team == team && p.idx != 0) { const float d = hyp(p.x - x, p.y - y); if (d < bd) { bd = d; tk = &p; } }
		}
	}
	float fx, fy;
	if (type == LockType::Throw) { fx = teams[team].dir * .4f; fy = y < CY ? 1.f : -1.f; }
	else if (type == LockType::Corner) { fx = x < PW / 2 ? 1.f : -1.f; fy = (CY - y) / 30; }
	else if (type == LockType::Free || type == LockType::Penalty) { fx = GoalX(team) - x; fy = CY - y; }
	else { fx = (float)teams[team].dir; fy = 0; }
	const float l = hyp(fx, fy); fx /= l; fy /= l;
	tk->x = x - fx * .7f; tk->y = y - fy * .7f; tk->vx = tk->vy = 0; tk->face = std::atan2(fy, fx);
	ball.owner = tk; ball.lastTeam = team; ball.last = tk; taker = tk; tk->holdT = 0;
	for (Player& p : players) { p.slideT = 0; p.recT = 0; p.recvT = 0; p.runT = 0; p.dive = 0; p.celebrate = 0; }
	if (team == 0 && !autoplay) ctrl = tk;
	if (type == LockType::Corner) st[team].corners++;
	if (type != LockType::Kickoff) Emit(Event::Type::Whistle, 1);
}

void Sim::Kickoff(int team)
{
	for (Player& p : players)
	{
		const TeamInfo& t = teams[p.team]; const Slot& f = F[p.idx];
		float fx = p.idx == 0 ? .03f : std::min(f.x * .85f, p.team == team ? .47f : .4f), fy = f.y;
		if (p.team == team && p.idx == 10) { fx = .49f; fy = .44f; }
		p.x = t.dir == 1 ? fx * PW : PW - fx * PW; p.y = t.dir == 1 ? fy * PH : (1 - fy) * PH;
		p.kx = p.x; p.ky = p.y; p.vx = p.vy = 0; p.face = t.dir == 1 ? 0 : kPi;
	}
	Player* tk = Find(team, 9);
	Restart(LockType::Kickoff, team, PW / 2, CY, tk);
	state = State::Play; stateT = 0;
	if (!autoplay) ctrl = team == 0 ? tk : Find(0, 9);
	Emit(Event::Type::Whistle, 1);
}

void Sim::Foul(Player& off, Player& vic)
{
	const int tm = vic.team; const float x = clampf(vic.x, 1, PW - 1), y = clampf(vic.y, 1, PH - 1);
	vic.recT = .9f; st[off.team].fouls++;
	if (off.slideFromBehind) { off.cards++; AddToast(std::string(off.cards >= 2 ? "Second yellow · " : "Yellow card · ") + off.name); }
	if (InBoxOf(off.team, x, y)) { Restart(LockType::Penalty, tm, GoalX(tm) - teams[tm].dir * 11.f, CY); AddToast(std::string("Penalty · ") + teams[tm].shortName); }
	else { Restart(LockType::Free, tm, x, y); AddToast(std::string("Foul · ") + off.name); }
}

void Sim::OffsideCall(Player& p)
{
	st[p.team].offsides++;
	Restart(LockType::Free, 1 - p.team, clampf(p.x, 1, PW - 1), clampf(p.y, 1, PH - 1));
	AddToast(std::string("Offside · ") + p.name);
}

void Sim::GoalScored(int team)
{
	teams[team].score++;
	Player* sc = ball.last; const bool og = sc && sc->team != team;
	scorers.push_back({ team, std::string(sc ? sc->name : "") + (og ? " (og)" : "") + " " + ClockText() });
	banner.active = true; banner.big = "GOAL"; banner.team = team; banner.t = 0;
	banner.small = sc ? (og ? std::string(sc->name) + " · own goal" : std::string(sc->name) + " · " + ClockText()) : teams[team].name;
	state = State::Goal; stateT = 0; kickTeam = 1 - team; lock = -1; taker = nullptr; gauge.active = false;
	ball.owner = nullptr; shake = 1; Emit(Event::Type::Roar, .85f); Emit(Event::Type::Whistle, 1);
	for (Player& p : players) if (p.team == team && p.idx) p.celebrate = 3;
	if (sc && !og) sc->celebrate = 3.5f;
	replayFrom = recCount;
}

void Sim::CheckLines(float px)
{
	if (state != State::Play) return;
	for (float end : { 0.f, PW })
	{
		const bool crossed = end == 0 ? (px >= 0 && ball.x < 0) : (px <= PW && ball.x > PW);
		if (!crossed) continue;
		const float dy = std::fabs(ball.y - CY), side = end == 0 ? 1.f : -1.f;
		const int attacking = teams[0].dir == 1 ? (end == PW ? 0 : 1) : (end == PW ? 1 : 0);
		if (std::fabs(dy - GW / 2) < .22f && ball.z < GH)
		{
			ball.x = end + side * .1f; ball.vx = -ball.vx * .55f; ball.vy += sgn(ball.y - CY) * (dy < GW / 2 ? -2.f : 2.f); ball.owner = nullptr;
			AddToast("Off the post!"); shake = .5f; Emit(Event::Type::Kick, 20); Emit(Event::Type::Roar, .5f); return;
		}
		if (dy < GW / 2 && std::fabs(ball.z - GH) < .18f)
		{
			ball.x = end + side * .1f; ball.vx = -ball.vx * .45f; ball.vz = -std::fabs(ball.vz) * .4f - 1;
			AddToast("Off the bar!"); shake = .5f; Emit(Event::Type::Kick, 20); Emit(Event::Type::Roar, .5f); return;
		}
		if (dy < GW / 2 && ball.z < GH) { GoalScored(attacking); return; }
		const int defending = 1 - attacking;
		if (ball.shot) Emit(Event::Type::Roar, .4f);
		if (ball.lastTeam == defending)
		{
			Restart(LockType::Corner, attacking, end == 0 ? .5f : PW - .5f, ball.y < CY ? .5f : PH - .5f);
			AddToast(std::string("Corner · ") + teams[attacking].shortName);
		}
		else { Restart(LockType::GoalKick, defending, end == 0 ? 5.5f : PW - 5.5f, CY + (ball.y < CY ? -6.f : 6.f)); AddToast("Goal kick"); }
		return;
	}
	if (ball.y < 0 || ball.y > PH)
	{
		const int t = 1 - ball.lastTeam;
		Restart(LockType::Throw, t, clampf(ball.x, 1, PW - 1), ball.y < 0 ? .3f : PH - .3f);
		AddToast(std::string("Throw-in · ") + teams[t].shortName);
	}
}

// ---------------------------------------------------------------- positioning & AI
Sim::V2 Sim::HomePos(const Player& p) const
{
	const Slot& f = F[p.idx]; const int dir = teams[p.team].dir;
	if (lock >= 0 && lockType == LockType::Kickoff) return { p.kx, p.ky };
	if (lock >= 0 && lockType == LockType::Corner)
	{
		const bool att = p.team == lock;
		const int* ids = att ? CORNER_ATT_IDS : CORNER_DEF_IDS;
		for (int k = 0; k < 8; k++)
			if (ids[k] == p.idx)
			{
				const float ex = ball.x < PW / 2 ? 0 : PW, s = ex == 0 ? 1.f : -1.f, ys = ball.y < CY ? 1.f : -1.f;
				const float* sl = att ? CORNER_ATT[k] : CORNER_DEF[k];
				return { ex + s * sl[0], CY + sl[1] * ys };
			}
	}
	const float bp = dir == 1 ? ball.x / PW : 1 - ball.x / PW;
	const bool inPoss = PossTeam() == p.team;
	const float fx = clampf(f.x * .75f + bp * .4f + (inPoss ? .05f : -.03f), .05f, .92f);
	const float fy = .5f + (f.y - .5f) * (inPoss ? 1.05f : .78f);
	float x = dir == 1 ? fx * PW : PW - fx * PW;
	float y = (dir == 1 ? fy : 1 - fy) * PH + (ball.y - CY) * .3f;
	if (lock >= 0 && lockType == LockType::Penalty && taker != &p)
	{
		const float tgx = GoalX(lock);
		if (std::fabs(x - tgx) < 18) x = tgx - teams[lock].dir * 18.f;
	}
	if (lock < 0 && p.idx >= 5) x = OnsideX(p, x);
	y += std::sin(simTime * .5f + p.idx * 1.7f) * 1.2f;
	return { clampf(x, 1, PW - 1), clampf(y, 1.5f, PH - 1.5f) };
}

Sim::V2 Sim::Seek(const Player& p, float tx, float ty, float spd, float arrive)
{
	const float dx = tx - p.x, dy = ty - p.y, d = hyp(dx, dy);
	if (d < .25f) return { 0, 0 };
	const float s = d < arrive ? spd * d / arrive : spd;
	return { dx / d * s, dy / d * s };
}

void Sim::AiSetPiece(Player& p)
{
	const int tm = p.team;
	if (lockType == LockType::Penalty) { DoShoot(p, .55f + Rnd() * .2f, (Rnd() < .5f ? -1 : 1) * (.4f + Rnd() * .5f)); return; }
	if (lockType == LockType::Free && hyp(GoalX(tm) - p.x, CY - p.y) < 27) { DoShoot(p, .68f, (Rnd() - .5f) * 1.6f); return; }
	if (lockType == LockType::Corner)
	{
		Player* best = nullptr; float bs = -1e9f; const float gx = GoalX(tm);
		for (Player& t : players)
			if (t.team == tm && &t != &p && t.idx)
			{
				const float s = -hyp(t.x - (gx - teams[tm].dir * 9), t.y - CY) * .3f + Openness(t) * .4f + Rnd();
				if (s > bs) { bs = s; best = &t; }
			}
		DoPass(p, 0, 0, PassKind::Lob, best, .5f); return;
	}
	if (lockType == LockType::GoalKick)
	{
		Pick pk; const bool ok = PickReceiver(p, 0, 0, PassKind::Lob, 0, false, pk);
		DoPass(p, 0, 0, ok && Dist(p, *pk.r) > 25 ? PassKind::Lob : PassKind::Ground, pk.r); return;
	}
	if (lockType == LockType::Kickoff) { DoPass(p, 0, 0, PassKind::Ground, Find(tm, 6)); return; }
	Pick pk; PickReceiver(p, 0, 0, PassKind::Ground, 0, false, pk);
	DoPass(p, 0, 0, PassKind::Ground, pk.r);
}

bool Sim::SpaceAhead(const Player& p, int dir) const
{
	for (const Player& q : players)
	{
		if (q.team == p.team) continue;
		const float dx = q.x - p.x, dy = q.y - p.y, d = hyp(dx, dy);
		if (d < 7 && dx * dir / (d == 0 ? 1 : d) > .45f) return false;
	}
	return true;
}

Sim::V2 Sim::AiCarrier(Player& p, float dt)
{
	const int dir = teams[p.team].dir; const float gx = GoalX(p.team);
	if (taker == &p && lock == p.team)
	{
		const float wait = (lockType == LockType::Corner || lockType == LockType::Free || lockType == LockType::Penalty) ? 2.3f : 1.2f;
		if (lockT > wait) AiSetPiece(p);
		return { 0, 0 };
	}
	const float dg = hyp(gx - p.x, CY - p.y), pr = NearestOppDist(p); const bool open = SpaceAhead(p, dir);
	p.aiT -= dt;
	if (p.aiT <= 0)
	{
		p.aiT = ai.think * (.6f + Rnd() * .8f);
		const bool angOk = std::fabs(p.y - CY) < dg * .9f;
		const float pShoot = dg < 11 ? .85f : dg < 17 ? .55f : dg < 25 ? .2f : 0;
		if (angOk && Rnd() < pShoot)
		{
			const Player* gk = Find(1 - p.team, 0);
			DoShoot(p, .5f + Rnd() * .4f, (gk->y > CY ? -1 : 1) * (.35f + Rnd() * .55f)); return { 0, 0 };
		}
		if (std::fabs(p.x - gx) < 16 && std::fabs(p.y - CY) > 13 && Rnd() < .55f)
		{
			Pick pk;
			if (PickReceiver(p, gx - dir * 8 - p.x, CY - p.y, PassKind::Lob, 0, false, pk)) { DoPass(p, 0, 0, PassKind::Lob, pk.r, .45f); return { 0, 0 }; }
		}
		Pick pk; const bool ok = PickReceiver(p, 0, 0, PassKind::Ground, 0, false, pk);
		const float pPass = pr < 3.4f ? .8f : open ? .16f : .45f;
		if (ok && pk.s > -.6f && Rnd() < pPass)
		{
			const float fwd = (pk.r->x - p.x) * dir, d = Dist(p, *pk.r);
			const PassKind kind = fwd > 6 && pk.r->idx >= 5 && Rnd() < .38f ? PassKind::Through
				: (d > 30 || (std::fabs(pk.r->y - p.y) > 28 && Rnd() < .5f)) ? PassKind::Lob : PassKind::Ground;
			DoPass(p, 0, 0, kind, pk.r, .35f + Rnd() * .3f); return { 0, 0 };
		}
	}
	float ux = (float)dir, uy = (CY - p.y) / (dg + 12) * 1.6f;
	for (const Player& q : players)
	{
		if (q.team == p.team) continue;
		const float dx = p.x - q.x, dy = p.y - q.y, d = hyp(dx, dy);
		if (d < 7 && d > .01f && (q.x - p.x) * dir > -2) { const float w = (7 - d) / 7 * 1.4f; ux += dx / d * w * .5f; uy += dy / d * w; }
	}
	if (p.y < 3) uy += .8f;
	if (p.y > PH - 3) uy -= .8f;
	float l = hyp(ux, uy); if (l == 0) l = 1; ux /= l; uy /= l;
	p.sprinting = open && pr > 4 && p.stam > .25f;
	const float sp = (p.sprinting ? SPRINT : RUN) * .93f * SpdOf(p);
	return { ux * sp, uy * sp };
}

Sim::V2 Sim::OffBall(Player& p, Player* chaser)
{
	const float sp = RUN * SpdOf(p); const TeamInfo& tm = teams[p.team];
	p.sprinting = false; p.mode = DefMode::None;
	if (lock >= 0)
	{
		const V2 h = HomePos(p);
		if (p.team != lock)
		{
			const float d = DistBall(p);
			if (d < 9.3f) { const float dd = d == 0 ? 1 : d; return { (p.x - ball.x) / dd * sp, (p.y - ball.y) / dd * sp }; }
		}
		return Seek(p, h.x, h.y, sp * 1.1f, 3);
	}
	if (p.recvT > 0 && !ball.owner) { const V2 ip = InterceptPoint(p, sp * 1.2f); p.sprinting = true; return Seek(p, ip.x, ip.y, SPRINT * SpdOf(p), .5f); }
	if (p.runT > 0 && (PossTeam() == p.team || (!ball.owner && passTarget == &p))) { p.sprinting = true; return Seek(p, p.rx, p.ry, SPRINT * .95f * SpdOf(p), 1); }
	if (&p == chaser)
	{
		if (ball.owner)
		{
			const Player& o = *ball.owner; const float og = OwnGoalX(p.team), gs = (og - o.x) > 0 ? .7f : -.7f;
			const float tx = o.x + o.vx * .35f + gs, ty = o.y + o.vy * .35f;
			const bool far = hyp(tx - p.x, ty - p.y) > 5; p.sprinting = far;
			const float s = p.team == 0 && !autoplay && !dbl ? sp * .8f : (far ? SPRINT : RUN) * SpdOf(p) * (p.team == 1 ? ai.press : 1);
			return Seek(p, tx, ty, s, .4f);
		}
		const V2 ip = InterceptPoint(p, sp * 1.2f); p.sprinting = true;
		return Seek(p, ip.x, ip.y, SPRINT * SpdOf(p), .3f);
	}
	if (PossTeam() == p.team && p.idx >= 5 && p.runT <= 0 && Rnd() < STEP * .25f && std::fabs(ball.x - p.x) < 30)
	{
		const float rx = clampf(p.x + tm.dir * (6 + Rnd() * 8), 3, PW - 3);
		p.rx = OnsideX(p, rx); p.ry = clampf(p.y + (CY - p.y) * .3f + (Rnd() - .5f) * 10, 4, PH - 4); p.runT = 1.6f;
	}
	const V2 h = HomePos(p); const float far = hyp(h.x - p.x, h.y - p.y);
	return Seek(p, h.x, h.y, far > 10 ? sp * 1.15f : sp * .8f, 3);
}

Sim::V2 Sim::GkUpdate(Player& p, float dt)
{
	const int tm = p.team, d = teams[tm].dir; const float og = OwnGoalX(tm);
	const float skill = (tm == 0 && !autoplay) ? .9f : ai.gk;
	p.dive = std::max(0.f, p.dive - dt);
	if (ball.owner == &p)
	{
		p.holdT += dt;
		const bool userGK = tm == 0 && !autoplay && ctrl == &p;
		if (lock == tm && taker == &p) { if ((!userGK && lockT > 1.4f) || lockT > 6) AiSetPiece(p); return { 0, 0 }; }
		if ((!userGK && p.holdT > 1.1f) || p.holdT > 5)
		{
			Pick pk; const bool ok = PickReceiver(p, 0, 0, PassKind::Lob, 0, false, pk);
			DoPass(p, 0, 0, ok && Dist(p, *pk.r) > 26 ? PassKind::Lob : PassKind::Ground, pk.r);
		}
		return { 0, 0 };
	}
	float tx = 0, ty = 0, spd = 5; bool have = false;
	if (!ball.owner && ball.vx * -d > 5)
	{
		const float t = (ball.x - og) / (-ball.vx);
		if (t > 0 && t < 1.7f)
		{
			const float yc = ball.y + ball.vy * t;
			if (std::fabs(yc - CY) < GW / 2 + 1.5f)
			{
				ty = clampf(yc, CY - GW / 2 - .2f, CY + GW / 2 + .2f); tx = og + d * .8f; spd = 8 * skill; have = true;
				if (std::fabs(ty - p.y) > 1.2f && p.dive <= 0)
				{
					p.dive = .55f; const float sx = -std::sin(p.face), sy = std::cos(p.face);
					p.diveDir = sgn((tx - p.x) * sx + (ty - p.y) * sy); if (p.diveDir == 0) p.diveDir = 1;
				}
			}
		}
	}
	if (!have)
	{
		float db = hyp(ball.x - og, ball.y - CY); if (db == 0) db = 1;
		bool myTeamClosest = true;
		for (const Player& q : players) if (q.team == tm && &q != &p && DistBall(q) < DistBall(p)) { myTeamClosest = false; break; }
		if (!ball.owner && InBoxOf(tm, ball.x, ball.y) && hyp(ball.vx, ball.vy) < 12 && myTeamClosest) { tx = ball.x; ty = ball.y; spd = 7; }
		else if (ball.owner && ball.owner->team != tm && InBoxOf(tm, ball.x, ball.y) && DistBall(p) < 7) { tx = ball.x; ty = ball.y; spd = 6.5f * skill; }
		else
		{
			const float k = std::min(5.f, db * .17f);
			tx = og + (ball.x - og) / db * k; ty = clampf(CY + (ball.y - CY) / db * k, CY - GW / 2 - .4f, CY + GW / 2 + .4f);
		}
	}
	if (!ball.owner && p.kickCool <= 0 && state == State::Play)
	{
		const float dd = DistBall(p), reach = .95f + (p.dive > 0 ? .95f * skill : .35f);
		const bool inArea = std::fabs(ball.x - og) < 17.5f && std::fabs(ball.y - CY) < 21;
		if (inArea && dd < reach && ball.z < 2.6f && !ball.gkBeat)
		{
			const float sp = hyp3(ball.vx, ball.vy, ball.vz); const bool wasShot = ball.shot;
			// one save roll per shot: faster, wider and higher shots are harder to stop
			const float pSave = sp < 11 ? 1 : clampf(skill * (1.3f - sp / 40 - dd * .22f - (ball.z > 1.8f ? .15f : 0)), .08f, .95f);
			if (Rnd() >= pSave) { ball.gkBeat = true; if (p.dive <= 0) { p.dive = .5f; p.diveDir = Rnd() < .5f ? 1.f : -1.f; } }
			else if (sp < 11 || (sp < 22 && Rnd() < .65f))
			{
				ball.owner = &p; ball.vx = ball.vy = ball.vz = 0; ball.z = 0; ball.lastTeam = tm; ball.last = &p; ball.shot = false; ball.offside.clear(); p.holdT = 0;
				if (wasShot) { AddToast(std::string("Saved · ") + p.name); shake = .3f; Emit(Event::Type::Roar, .45f); }
				if (tm == 0 && !autoplay) ctrl = &p;
			}
			else
			{
				ball.vx = d * std::fabs(ball.vx) * .35f + d * 2; ball.vy = (ball.y < p.y ? -1 : 1) * (4 + Rnd() * 6); ball.vz = 2 + Rnd() * 3;
				ball.lastTeam = tm; ball.last = &p; ball.shot = false; ball.offside.clear(); p.kickCool = .7f;
				AddToast(std::string("Parried · ") + p.name); shake = .4f; Emit(Event::Type::Kick, 18); Emit(Event::Type::Roar, .5f);
			}
		}
	}
	return Seek(p, tx, ty, spd, 1);
}

// ---------------------------------------------------------------- user
void Sim::ExecAction(Player& p, Act kind, float power, float dx, float dy, float lat)
{
	const bool taking = lock == 0 && taker == &p;
	if (kind == Act::Shoot)
	{
		if (taking && lockType == LockType::Throw) DoPass(p, dx, dy, PassKind::Ground, nullptr, power);
		else DoShoot(p, power, lat);
	}
	else DoPass(p, dx, dy, kind == Act::Thru ? PassKind::Through : kind == Act::Pass ? PassKind::Ground : PassKind::Lob, nullptr, power);
}

Sim::V2 Sim::UserControl(Player& p, float dt)
{
	const float mx = in.mx, my = in.my, m = hyp(mx, my);
	const bool has = ball.owner == &p, oppHas = PossTeam() == 1;
	const bool taking = lock == 0 && taker == &p;
	const bool ready = !taking || lockT > .45f;
	const float dx = m > .2f ? mx / m : 0, dy = m > .2f ? my / m : 0;
	dbl = in.thru && oppHas;
	p.shield = has && in.shield && !taking; p.mode = DefMode::None;
	const bool attacking = has || (!ball.owner && DistBall(p) < 6) || p.recvT > 0 || taking;
	if (attacking)
	{
		for (Act k : { Act::Pass, Act::Thru, Act::Lob, Act::Shoot })
		{
			if (!Pressed(k)) continue;
			if (gauge.active && gauge.kind == Act::Shoot && k == Act::Pass && has) // shot feint
			{
				gauge.active = false; p.feintT = .4f; p.vx *= .3f; p.vy *= .3f;
				for (Player& q : players)
					if (q.team == 1 && Dist(q, p) < 3.5f && Rnd() < .55f) { q.recT = .45f; q.vx += (q.x - p.x) * 1.5f; q.vy += (q.y - p.y) * 1.5f; }
				AddToast("Shot feint"); break;
			}
			gauge = { true, k, 0 }; break;
		}
		if (gauge.active)
		{
			if (in.Get(gauge.kind)) gauge.power = std::min(1.f, gauge.power + dt / (gauge.kind == Act::Shoot ? .9f : .7f));
			if (Released(gauge.kind) || (!in.Get(gauge.kind) && !prev.Get(gauge.kind)))
			{
				gauge.active = false;
				if (has && ready) ExecAction(p, gauge.kind, gauge.power, dx, dy, my);
				else if (!has) queue = { true, gauge.kind, gauge.power, dx, dy, my, .8f };
			}
		}
	}
	else
	{
		gauge.active = false;
		// no tackling while the ball is dead for a set piece
		if (Pressed(Act::Lob) && lock < 0 && p.slideT <= 0 && p.recT <= 0) StartSlide(p, mx, my);
	}
	if (taking) { if (m > .2f) p.face = std::atan2(my, mx); return { 0, 0 }; }
	p.sprinting = in.sprint && m > .1f && p.stam > .05f && !p.shield;
	float sp = p.sprinting ? SPRINT * (.75f + .25f * p.stam) : RUN;
	if (p.shield) sp = SHIELD_SPD;
	if (has) sp *= .94f;
	if (!has && oppHas)
	{
		const Player& o = *ball.owner;
		if (in.shoot) // pressure: go hard at the ball
		{
			p.mode = DefMode::Press;
			return Seek(p, o.x + o.vx * .3f, o.y + o.vy * .3f, in.sprint ? SPRINT : RUN * 1.05f, .2f);
		}
		if (in.pass) // match-up: shadow goal-side and face the carrier
		{
			p.mode = DefMode::Contain;
			const float og = OwnGoalX(0), gx = og - o.x, gy = CY - o.y; float gl = hyp(gx, gy); if (gl == 0) gl = 1;
			const float tx = o.x + gx / gl * 1.7f + o.vx * .25f + mx * 1.2f, ty = o.y + gy / gl * 1.7f + o.vy * .25f + my * 1.2f;
			const V2 v = Seek(p, tx, ty, in.sprint ? SPRINT : RUN * .95f, 1.2f);
			p.faceTo = std::atan2(o.y - p.y, o.x - p.x);
			return v;
		}
	}
	if (!has && !ball.owner && p.recvT > 0 && m < .2f) { const V2 ip = InterceptPoint(p, RUN); return Seek(p, ip.x, ip.y, RUN, .4f); }
	if (!has && !ball.owner && in.pass && m < .2f) { const V2 ip = InterceptPoint(p, sp); return Seek(p, ip.x, ip.y, sp, .3f); }
	return { mx * sp, my * sp };
}

Player* Sim::NearestToBall(int team, float* time)
{
	Player* best = nullptr; float bt = 1e9f;
	for (Player& p : players)
	{
		if (p.team != team || p.idx == 0) continue;
		float t;
		if (ball.owner) t = DistBall(p) / RUN; else InterceptPoint(p, RUN, &t);
		if (t < bt) { bt = t; best = &p; }
	}
	if (time) *time = bt;
	return best;
}

void Sim::AutoSwitch(float dt)
{
	if (autoplay) { ctrl = nullptr; return; }
	const int pt = PossTeam();
	if (pt == 0) { ctrl = ball.owner; prevOwnerTeam = 0; return; }
	if (in.sw && !prev.sw)
	{
		Player* best = nullptr; float bd = 1e9f;
		for (Player& p : players)
			if (p.team == 0 && p.idx && &p != ctrl) { const float d = DistBall(p) + (p.x > ball.x ? 3 : 0); if (d < bd) { bd = d; best = &p; } }
		if (best) ctrl = best;
		switchT = 1.2f; return;
	}
	switchT -= dt;
	if (pt == 1 && prevOwnerTeam != 1) { if (Player* n = NearestToBall(0)) ctrl = n; switchT = 1; }
	prevOwnerTeam = pt;
	if (pt < 0 && switchT <= 0)
	{
		for (Player& p : players) if (p.team == 0 && p.recvT > 0) { ctrl = &p; return; }
		float nt; Player* n = NearestToBall(0, &nt);
		float ct = 0; if (ctrl) InterceptPoint(*ctrl, RUN, &ct);
		if (n && n != ctrl && (!ctrl || ct > nt + .8f)) { ctrl = n; switchT = .6f; }
	}
	if (!ctrl || (ctrl->idx == 0 && ball.owner != ctrl)) ctrl = NearestToBall(0);
}

// ---------------------------------------------------------------- simulation
void Sim::MovePlayer(Player& p, V2 des, float dt)
{
	if (p.slideT > 0)
	{
		p.slideT -= dt; const float k = std::exp(-2.4f * dt); p.vx *= k; p.vy *= k;
		if ((!ball.owner || ball.owner->team != p.team) && !p.slideWon && DistBall(p) < 1.35f && ball.z < .8f)
		{
			Player* o = ball.owner; float sd = p.Speed(); if (sd == 0) sd = 1;
			if (o) o->recT = .55f;
			ball.owner = nullptr; ball.vx = p.vx / sd * 7 + (Rnd() - .5f) * 3; ball.vy = p.vy / sd * 7 + (Rnd() - .5f) * 3; ball.vz = .5f;
			ball.lastTeam = p.team; ball.last = &p; ball.shot = false; ball.offside.clear(); p.slideWon = true; shake = .25f; Emit(Event::Type::Kick, 10);
			if (o) AddToast(std::string("Clean tackle · ") + p.name);
		}
		if (!p.slideWon && state == State::Play)
			for (Player& q : players)
				if (q.team != p.team && q.idx && hyp(q.x - p.x, q.y - p.y) < 1 && q.recT <= 0) { Foul(p, q); break; }
		if (p.slideT <= 0) p.recT = .6f;
	}
	else if (p.recT > 0) { p.recT -= dt; const float k = std::exp(-6 * dt); p.vx *= k; p.vy *= k; }
	else
	{
		const float a = ball.owner == &p ? 5.5f : 7.5f, k = std::min(1.f, a * dt);
		p.vx += (des.x - p.vx) * k; p.vy += (des.y - p.vy) * k;
	}
	p.x += p.vx * dt; p.y += p.vy * dt;
	const float s = p.Speed();
	p.phase += s * dt * 1.9f + dt * .5f;
	if (p.mode == DefMode::Contain) p.face = AngTo(p.face, p.faceTo, 10 * dt);
	else if (s > .4f && p.slideT <= 0 && p.recT <= 0)
	{
		const float rate = ball.owner == &p ? (p.sprinting ? 3.8f : 7.5f) : 12;
		p.face = AngTo(p.face, std::atan2(p.vy, p.vx), rate * dt);
	}
	if (p.sprinting && s > 6) p.stam = std::max(0.f, p.stam - dt * .1f); else p.stam = std::min(1.f, p.stam + dt * .045f);
	p.x = clampf(p.x, -3, PW + 3); p.y = clampf(p.y, -3, PH + 3);
	p.kickCool = std::max(0.f, p.kickCool - dt); p.stealCool = std::max(0.f, p.stealCool - dt);
	p.recvT = std::max(0.f, p.recvT - dt); p.runT = std::max(0.f, p.runT - dt);
	p.kickAnim = std::max(0.f, p.kickAnim - dt); p.jump = std::max(0.f, p.jump - dt); p.feintT = std::max(0.f, p.feintT - dt);
	p.celebrate = std::max(0.f, p.celebrate - dt);
}

void Sim::BallUpdate(float dt)
{
	ball.protect = std::max(0.f, ball.protect - dt);
	if (ball.owner)
	{
		const Player& p = *ball.owner; const float s = p.Speed();
		// close control walking; knock-ons ahead when sprinting
		const float knock = p.sprinting ? .55f + std::max(0.f, std::sin(p.phase * .5f)) * 1.3f : std::fabs(std::sin(p.phase * .5f)) * .12f;
		const float off = (p.shield ? .5f : .75f) + knock;
		float ang = p.face; if (p.feintT > 0) ang += std::sin(p.feintT * 16) * .8f;
		const float tx = p.x + std::cos(ang) * off, ty = p.y + std::sin(ang) * off;
		const float k = std::min(1.f, dt * (p.sprinting ? 10 : 18));
		ball.x += (tx - ball.x) * k; ball.y += (ty - ball.y) * k; ball.z = 0; ball.vz = 0; ball.vx = p.vx; ball.vy = p.vy;
		ball.spin += s * dt * 5.5f;
		return;
	}
	ball.x += ball.vx * dt; ball.y += ball.vy * dt;
	if (ball.z > 0 || ball.vz > 0)
	{
		ball.vz -= G * dt; ball.z += ball.vz * dt; const float k = std::exp(-KA * dt); ball.vx *= k; ball.vy *= k;
		if (ball.z <= 0)
		{
			ball.z = 0;
			if (ball.vz < -1.6f) { ball.vz = -ball.vz * .48f; ball.vx *= .82f; ball.vy *= .82f; } else ball.vz = 0;
		}
	}
	else
	{
		const float k = std::exp(-KG * dt); ball.vx *= k; ball.vy *= k;
		if (hyp(ball.vx, ball.vy) < .3f) ball.vx = ball.vy = 0;
	}
	ball.spin += hyp(ball.vx, ball.vy) * dt * 5.5f;
	if (state == State::Goal && (ball.x < 0 || ball.x > PW)) // keep the ball in the net
	{
		if (ball.x < -1.8f) { ball.x = -1.8f; ball.vx = std::fabs(ball.vx) * .1f; }
		if (ball.x > PW + 1.8f) { ball.x = PW + 1.8f; ball.vx = -std::fabs(ball.vx) * .1f; }
		ball.y = clampf(ball.y, CY - GW / 2 + .2f, CY + GW / 2 - .2f);
		if (ball.z > GH - .15f) { ball.z = GH - .15f; ball.vz = 0; }
	}
}

void Sim::Possession(float dt)
{
	if (state != State::Play) return;
	if (!ball.owner)
	{
		Player* best = nullptr; float bd = 1e9f;
		for (Player& p : players)
		{
			if (p.idx == 0 || p.kickCool > 0 || p.recT > 0 || p.slideT > 0) continue;
			const float d = DistBall(p);
			if (d < 1.05f && d < bd && ball.z < 2.3f) { bd = d; best = &p; }
		}
		if (!best) return;
		Player& p = *best; const bool isUser = &p == ctrl && !autoplay;
		if (!ball.offside.empty())
		{
			if (std::find(ball.offside.begin(), ball.offside.end(), &p) != ball.offside.end()) { OffsideCall(p); return; }
			ball.offside.clear();
		}
		if (ball.z >= 1.f)
		{
			p.jump = .5f;
			const bool nearGoal = hyp(GoalX(p.team) - p.x, CY - p.y) < 18;
			const bool q = queue.active;
			if ((isUser && q && queue.kind == Act::Shoot) || (!isUser && nearGoal && (p.team == 1 || autoplay) && Rnd() < .7f))
			{
				const float pw = q ? queue.power : .6f, lat = q ? queue.lat : (Rnd() - .5f) * 1.6f;
				queue.active = false;
				DoShoot(p, pw, lat, true); AddToast(std::string("Header · ") + p.name);
			}
			else if (!isUser && InBoxOf(p.team, p.x, p.y)) Kick(p, teams[p.team].dir * 14.f, (p.y < CY ? -1 : 1) * 6.f, 7, nullptr, false);
			else { ball.vx *= .25f; ball.vy *= .25f; ball.vz = 1.5f; p.kickCool = .2f; ball.lastTeam = p.team; ball.last = &p; }
			return;
		}
		const float rel = hyp(ball.vx - p.vx, ball.vy - p.vy);
		if (rel > 24 && Rnd() < .45f)
		{
			ball.vx = -ball.vx * .25f + (Rnd() - .5f) * 6; ball.vy = -ball.vy * .25f + (Rnd() - .5f) * 6;
			p.kickCool = .25f; ball.lastTeam = p.team; ball.last = &p; return;
		}
		ball.owner = &p; ball.protect = .3f; ball.z = 0; ball.vz = 0; ball.lastTeam = p.team; ball.last = &p; ball.shot = false; passTarget = nullptr;
		for (Player& q : players) if (q.team == p.team) q.recvT = 0;
		if (UserTeam(p))
		{
			ctrl = &p;
			if (queue.active && queue.t > 0) { const Queued q = queue; queue.active = false; ExecAction(p, q.kind, q.power, q.dx, q.dy, q.lat); }
		}
		return;
	}
	if (lock >= 0 || ball.protect > 0) return;
	Player& o = *ball.owner;
	for (Player& d : players)
	{
		if (d.team == o.team || d.idx == 0 || d.stealCool > 0 || d.recT > 0 || d.slideT > 0) continue;
		if (DistBall(d) > 1.25f) continue;
		float od = Dist(d, o); if (od == 0) od = 1;
		const float side = ((d.x - o.x) * std::cos(o.face) + (d.y - o.y) * std::sin(o.face)) / od;
		float rate;
		if (d.team == 1 || autoplay) rate = ai.steal;
		else if (&d == ctrl) rate = d.mode == DefMode::Press ? 2.6f : d.mode == DefMode::Contain ? (side > .2f ? 2.2f : .9f) : 1.2f;
		else rate = dbl ? 1.6f : .9f;
		if (o.sprinting) rate *= 1.4f;
		if (side < -.3f) rate *= .55f;
		if (o.shield) rate *= .4f;
		if (UserTeam(o)) rate *= .9f;
		// pressure can be beaten by a sharp change of direction
		if (d.mode == DefMode::Press && o.sprinting && side < 0 && Rnd() < dt * .9f) { d.recT = .35f; continue; }
		if (Rnd() < rate * dt)
		{
			d.stealCool = .6f; o.recT = .35f;
			if (Rnd() < .55f) { ball.owner = &d; ball.protect = .45f; ball.lastTeam = d.team; ball.last = &d; if (UserTeam(d)) ctrl = &d; }
			else
			{
				ball.owner = nullptr; const float a = Rnd() * 2 * kPi;
				ball.vx = std::cos(a) * 4 + d.vx * .5f; ball.vy = std::sin(a) * 4 + d.vy * .5f; ball.lastTeam = d.team; ball.last = &d;
			}
			ball.offside.clear();
			AddToast(std::string("Tackle · ") + d.name); Emit(Event::Type::Kick, 8);
			return;
		}
	}
}

void Sim::Separate()
{
	for (int i = 0; i < 22; i++)
		for (int j = i + 1; j < 22; j++)
		{
			Player& a = players[i]; Player& b = players[j];
			const float dx = b.x - a.x, dy = b.y - a.y, d = hyp(dx, dy);
			if (d < .9f && d > .001f) { const float push = (.9f - d) / 2, ux = dx / d, uy = dy / d; a.x -= ux * push; a.y -= uy * push; b.x += ux * push; b.y += uy * push; }
		}
}

void Sim::Step(const Input& input, float dt)
{
	prev = in; in = input;
	const float m = hyp(in.mx, in.my); if (m > 1) { in.mx /= m; in.my /= m; }
	simTime += dt;
	for (Toast& tt : toasts) tt.t += dt;
	toasts.erase(std::remove_if(toasts.begin(), toasts.end(), [](const Toast& x) { return x.t >= 2.6f; }), toasts.end());
	if (banner.active) banner.t += dt;
	shake = std::max(0.f, shake - dt * 1.4f);
	stateT += dt;
	auto Crowd = [this](float target) { crowd += (target - crowd) * .02f; };
	if (state == State::FullTime || state == State::HalfTime) { Crowd(.07f); return; }
	if (state == State::Intro)
	{
		if (stateT > 4.2f || (stateT > .4f && AnyPressed())) { state = State::Play; stateT = 0; }
		Crowd(.12f); return;
	}
	if (state == State::Replay)
	{
		replayPos += dt * 30 * .55f;
		if (replayPos >= replayEnd || (stateT > .3f && AnyPressed())) { banner.active = false; Kickoff(kickTeam); }
		Crowd(.18f); return;
	}
	if (state == State::Play)
	{
		if (lock < 0)
		{
			clock += dt * 5400 / len;
			if (half == 1 && clock >= 2700) { clock = 2700; HalfTime(); return; }
			if (half == 2 && clock >= 5400) { clock = 5400; EndMatch(); return; }
		}
		else lockT += dt;
		if (ball.owner) st[ball.owner->team].poss += dt;
	}
	else if (state == State::Goal)
	{
		if (stateT > 3.2f || (stateT > .8f && AnyPressed())) StartReplay();
		if (state != State::Goal) return;
	}
	if (queue.active) { queue.t -= dt; if (queue.t <= 0) queue.active = false; }
	ComputeLines();
	if (state == State::Play) AutoSwitch(dt);

	Player* chaser[2] = { nullptr, nullptr };
	for (int tm = 0; tm < 2; tm++)
	{
		if (lock >= 0 || state != State::Play) continue;
		if (ball.owner && ball.owner->team == tm) continue;
		bool receiving = false;
		for (const Player& p : players) if (p.team == tm && p.recvT > 0) receiving = true;
		if (receiving && !ball.owner) continue;
		Player* best = NearestToBall(tm);
		if (tm == 0 && !autoplay)
		{
			if (best == ctrl)
			{
				best = nullptr;
				if (dbl)
				{
					float d2 = 1e9f;
					for (Player& p : players) if (p.team == 0 && p.idx && &p != ctrl) { const float d = DistBall(p); if (d < d2) { d2 = d; best = &p; } }
				}
			}
			else if (ball.owner && !dbl && best && DistBall(*best) > 9) best = nullptr;
		}
		chaser[tm] = best;
	}
	for (Player& p : players)
	{
		V2 des;
		const bool user = &p == ctrl && p.team == 0 && !autoplay;
		if (state != State::Play)
		{
			const V2 h = HomePos(p); des = Seek(p, h.x, h.y, RUN * .55f, 3);
			if (p.celebrate > 0)
			{
				const float cx = GoalX(p.team), cyy = ball.y < CY ? 2.f : PH - 2;
				des = Seek(p, cx - teams[p.team].dir * 3, cyy, (&p == ball.last ? SPRINT : RUN) * .85f, 2);
			}
		}
		else if (p.idx == 0 && ball.owner == &p && user) { GkUpdate(p, dt); des = UserControl(p, dt); }
		else if (p.idx == 0) des = GkUpdate(p, dt);
		else if (user) des = UserControl(p, dt);
		else if (ball.owner == &p) des = AiCarrier(p, dt);
		else des = OffBall(p, chaser[p.team]);
		MovePlayer(p, des, dt);
	}
	Separate();
	const float px = ball.x;
	BallUpdate(dt);
	Possession(dt);
	CheckLines(px);
	const float att = std::min(std::fabs(ball.x), std::fabs(PW - ball.x));
	Crowd(state == State::Goal ? .55f : .08f + clampf((30 - att) / 30, 0, 1) * .14f);
	Record();
}

// ---------------------------------------------------------------- replay
void Sim::Live(View& out) const
{
	for (int i = 0; i < 22; i++)
	{
		const Player& p = players[i];
		out.p[i] = { p.x, p.y, p.face, p.phase, p.Speed(), p.slideT, p.dive > 0 ? p.diveDir : 0.f, p.kickAnim, p.jump, p.celebrate > 0 };
	}
	out.bx = ball.x; out.by = ball.y;
	out.bz = ball.z + (lock >= 0 && lockType == LockType::Throw ? 2.1f : 0);
	out.spin = ball.spin; out.bdir = std::atan2(ball.vy, ball.vx);
}

void Sim::Record()
{
	if (++recTick % 2) return;
	Live(rec[recCount % REC_N]);
	recCount++;
}

void Sim::StartReplay()
{
	const int end = replayFrom + 20, start = std::max({ end - 150, recCount - REC_N + 2, 0 });
	if (end - start < 30) { banner.active = false; Kickoff(kickTeam); return; }
	replayPos = (float)start; replayEnd = (float)std::min(end, recCount - 1);
	state = State::Replay; stateT = 0;
}

void Sim::GetView(View& out) const
{
	if (state == State::Replay) out = rec[(int)replayPos % REC_N];
	else Live(out);
}

// ---------------------------------------------------------------- match flow
std::string Sim::ClockText() const
{
	const int m = std::min(half == 1 ? 45 : 90, (int)(clock / 60) + 1);
	return std::to_string(m) + "'";
}

std::string Sim::ScorersLine() const
{
	std::string s[2];
	for (const Scorer& sc : scorers) s[sc.team] += (s[sc.team].empty() ? "" : ", ") + sc.text;
	std::string out;
	if (!s[0].empty()) out += "Harbor: " + s[0];
	if (!s[0].empty() && !s[1].empty()) out += " · ";
	if (!s[1].empty()) out += "Ridge: " + s[1];
	return out.empty() ? "No goals yet." : out;
}

void Sim::ResetMatch(bool ap, int difficulty, float realSecondsPerMatch)
{
	teams[0].score = teams[1].score = 0; clock = 0; half = 1; autoplay = ap; banner.active = false; toasts.clear();
	diff = std::max(0, std::min(2, difficulty)); ai = DIFFS[ap ? 1 : diff]; len = realSecondsPerMatch;
	st[0] = st[1] = TeamStats(); scorers.clear();
	for (Player& p : players) { p.stam = 1; p.cards = 0; }
	ctrl = nullptr; queue.active = false; gauge.active = false; prevOwnerTeam = -2;
	Kickoff(0);
}

void Sim::StartSecondHalf()
{
	half = 2; Kickoff(1);
}

void Sim::HalfTime()
{
	Emit(Event::Type::Whistle, 2);
	if (autoplay) { half = 2; Kickoff(1); return; }
	state = State::HalfTime; stateT = 0; gauge.active = false;
}

void Sim::EndMatch()
{
	Emit(Event::Type::Whistle, 3);
	if (autoplay) { ResetMatch(true, diff, len); return; }
	state = State::FullTime; stateT = 0;
}
} // namespace TB
