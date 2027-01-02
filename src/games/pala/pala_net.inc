// Pala online (parte de pala_scene.cpp: métodos net* de PalaScene). Diseño: docs/ONLINE.md.
//
// La pelota avanza por pasos del reloj común (tick_), no por frames, y solo cambia de rumbo con una jugada (online::Event)
// que dice en qué paso exacto sale, de dónde y con qué velocidad. La misma jugada en el mismo paso da la misma trayectoria
// en todas las consolas. Quién decide cada jugada: la consola que lleva al jugador del turno (token_), y nadie más.

static Vec3 vecOf(const float* f) { return Vec3(f[0], f[1], f[2]); }

void PalaScene::netBegin() {
    net_ = true;
    info_ = online::match();
    for (int i = 0; i < n_; i++) {
        Player& p = pl_[i];
        p.col = i;
        p.prof = &info_.prof[i];
        p.pel.setup(Appearance::from(*p.prof));
    }
    target_ = palaPoints(info_.rounds);
#ifdef ONLINE_AUTO
    target_ = 2;  // prueba: partidos cortos (server.py --points 2)
#endif
    level_ = BOT_LEVELS[clampv(info_.level, 0, NUM_LEVELS - 1)];
    netOwners();
}

// Quién lleva a cada uno: una persona de aquí, la CPU desde aquí, u otra consola
void PalaScene::netOwners() {
    for (int i = 0; i < n_; i++) {
        Player& p = pl_[i];
        const bool human = info_.home[i] != online::NOBODY && info_.owner[i] == info_.home[i];
        const bool remote = info_.owner[i] != info_.me;
        if (p.bot == human || p.remote != remote) {  // cambia de manos: empieza de cero
            p.pending = p.botPlanned = p.botStarted = p.botDone = false;
            p.nCh = p.guideTry = 0;
            p.posed = false;
            p.botWait = 1.0f;
            p.ctl = Ctl();
        }
        p.bot = !human;
        p.remote = remote;
        p.released = false;
        p.pad = human && !remote && info_.local[i] >= 0 ? info_.local[i] : 0;
        p.assist = human ? &ASSIST_HUMAN : &ASSIST_CPU;
        p.guide = human && !remote;
#ifdef ONLINE_AUTO
        p.robot = human && !remote;
#endif
    }
}

// Vuelta a empezar: detrás llegan las jugadas desde el último tanto
void PalaScene::netReset() {
    info_ = online::match();
    for (int i = 0; i < n_; i++) {
        pl_[i].prof = &info_.prof[i];
        keepPos_[i] = pl_[i].pel.pos;
        pl_[i].greats = pl_[i].biparetas = 0;
    }
    netOwners();
    teamScore_[0] = teamScore_[1] = 0;
    nextServer_[0] = nextServer_[1] = 0;
    server_ = 0;
    longestRally_ = 0;
    resetPositions();
    state_ = ST_INTRO;
    stateTick_ = ballTick_ = resetTick_ = 0;
    stateT_ = 0;
    nWait_ = 0;
    chain_ = ballN_ = hitN_ = 0;
    token_ = 0;
    syncing_ = fresh_ = true;
    dropSent_ = false;
    limbo_.on = false;
    ballOff_ = Vec3();
}

// --- cola de jugadas ---
void PalaScene::netQueue(const online::Event& e) {
    for (int k = 0; k < nWait_; k++)
        if (wait_[k].n == e.n) {  // el mismo golpe, mejorado
            wait_[k] = e;
            return;
        }
    if (nWait_ == WAIT_N) {  // (no debería pasar)
        const online::Event first = wait_[0];
        memmove(wait_, wait_ + 1, sizeof(online::Event) * --nWait_);
        netApply(first);
    }
    wait_[nWait_++] = e;
}

// Una jugada decidida aquí: a los demás y a la cola propia
void PalaScene::netPut(online::Event& e) {
    chain_ = e.n;
    token_ = e.next;
    online::send(e);
    netQueue(e);
}

// Avanza la pelota hasta el paso `limit`, aplicando cada jugada en el suyo
void PalaScene::netRun(u32 limit) {
    while (true) {
        if (nWait_ && (s32)(wait_[0].tick - ballTick_) <= 0) {
            const online::Event e = wait_[0];
            memmove(wait_, wait_ + 1, sizeof(online::Event) * --nWait_);
            netApply(e);
            continue;
        }
        if ((s32)(limit - ballTick_) <= 0) break;
        if (!ball_.live) {
            const u32 next = nWait_ && (s32)(wait_[0].tick - limit) < 0 ? wait_[0].tick : limit;
            ballT_ += (next - ballTick_) / (float)online::TICKS;
            ballTick_ = next;
            continue;
        }
        BallEvent ev[4];
        const int k = ball_.stepN(1, ev, 4);
        ballTick_++;
        ballT_ += 1.0f / online::TICKS;
        sinceBounce_ += 1.0f / online::TICKS;
#ifdef ONLINE_AUTO
        if (ballTick_ % 60 == 0 && rally_ && !syncing_) {  // comprobación: la misma pelota en el mismo paso, bit a bit
            struct { u8 kind, rev; u16 n; u32 tick; float v[6]; } d = {
                0, ballRev_, ballN_, ballTick_, {ball_.pos.x, ball_.pos.y, ball_.pos.z, ball_.vel.x, ball_.vel.y, ball_.vel.z}};
            online::digest(&d, sizeof(d));
        }
#endif
        for (int q = 0; q < k; q++) onBallEvent(ev[q]);
    }
}

void PalaScene::netAdvance() {
    const Vec3 seen = seenBall();
    jumped_ = false;
    netRun(tick_);
    if (jumped_) {  // un golpe que ya había pasado: la pelota de verdad está en otro sitio; el dibujo va hacia ella
        ballOff_ = seen - ball_.pos;
        if (length(ballOff_) > 9.0f) ballOff_ = Vec3();
    }
}

void PalaScene::netApply(const online::Event& e) {
    switch (e.kind) {
        case online::EV_SERVE:
            if (state_ != ST_SERVE || server_ != e.player) {
                server_ = e.player;
                resetPositions();
                state_ = ST_SERVE;
                stateTick_ = resetTick_ = e.tick;
            }
            serveTick_ = e.tick;
            serveT_ = fmaxf(0.0f, (s32)(tick_ - e.tick) / (float)online::TICKS);
            serveAt_ = Vec3(e.pos[0], 0, e.pos[2] - SERVE_RUN_D);
            dropSent_ = false;
            if (pl_[e.player].remote && !syncing_) audio::play(SFX_MOVE, 0.4f, 1.2f);
            break;
        case online::EV_BALL: {
            const bool late = ball_.live && (s32)(ballTick_ - e.tick) > 0;
            ballTick_ = e.tick;
            ballN_ = e.n;
            ballRev_ = e.rev;
            limbo_.on = false;
            if (e.flags & online::F_DROP) {
                const Vec3 at = vecOf(e.pos);
                if (state_ != ST_SERVE) {
                    server_ = e.player;
                    resetPositions();
                }
                serveTick_ = e.tick - (u32)(SERVE_RUN_T * online::TICKS);
                serveT_ = fmaxf(0.0f, (s32)(tick_ - serveTick_) / (float)online::TICKS);
                dropSent_ = true;
                startDrop(e.player, &at);
                stateTick_ = e.tick;
                ballOff_ = Vec3();
                break;
            }
            state_ = ST_RALLY;
            rally_ = ball_.live = true;
            launch(e);
            rallyHits_ = e.rally;
            for (int k = 0; k < n_; k++) pl_[k].greats = e.greats[k], pl_[k].biparetas = e.biparetas[k];
            if (late) jumped_ = true;
            if (hitN_ == e.n && hitBy_ == e.player && !pl_[e.player].remote) noteHit(e.player, hitInfo_, hitTry_);
            if (!syncing_) netDoomed(e);
            break;
        }
        case online::EV_CLAIM: takeClaim(e.next); break;
        case online::EV_POINT:
            rallyHits_ = e.rally;
            finishPoint(clampv((int)e.loser, 0, 1), WHY_TEXT[e.why < WHY_N ? e.why : 0], vecOf(e.pos));
            // El marcador entero viene en la jugada: no puede ser distinto en dos pantallas
            for (int t = 0; t < 2; t++) teamScore_[t] = e.score[t], nextServer_[t] = (e.nextServer >> t) & 1;
            for (int k = 0; k < n_; k++) pl_[k].greats = e.greats[k], pl_[k].biparetas = e.biparetas[k];
            server_ = clampv((int)e.server, 0, n_ - 1);
            longestRally_ = e.longest;
            limbo_.on = false;
            stateTick_ = e.tick;
            break;
    }
}

// Golpe que va a ser falta antes de que nadie pueda darle (chapa, motz…): quien golpeó ya lo sabe y lo avisa al salir la
// pelota, así el tanto acaba a la vez en todas las pantallas
void PalaScene::netDoomed(const online::Event& e) {
    if (!(e.flags & online::F_DOOMED) || chain_ != e.n || !myTurn(e.player)) return;
    Ball b = ball_;
    for (u32 t = ballTick_ + 1; t < ballTick_ + 6 * online::TICKS; t++) {
        BallEvent ev[4];
        const int k = b.stepN(1, ev, 4);
        for (int q = 0; q < k; q++) {
            const Verdict v = judge(ev[q], false, serving_);
            if (v.why == WHY_NONE) continue;
            netPoint(v.who == WHO_MUST ? mustTeam_ : team(hitter_), v.why, ev[q].at, t);
            return;
        }
    }
}

// La pelota de aquí dice que el tanto ha acabado
void PalaScene::netEnd(int loser, Why why, const Vec3& at) {
#ifdef ONLINE_AUTO
    if (!limbo_.on && !syncing_ && !myTurn(token_)) {  // comprobación: los demás tienen que juzgar lo mismo
        const bool told = nWait_ && wait_[0].kind == online::EV_POINT;
        struct { u8 kind, why; u16 n; u32 tick; u8 loser, pad[3]; } d = {1, (u8)why, (u16)(chain_ - told), ballTick_, (u8)loser, {0, 0, 0}};
        online::digest(&d, sizeof(d));
    }
#endif
    if (nWait_) return;  // ya se sabe lo que pasa
    if (!syncing_ && myTurn(token_)) {
        netPoint(loser, why, at, ballTick_);
    } else if (!limbo_.on) {
        limbo_.on = true;
        limbo_.loser = loser;
        limbo_.why = why;
        limbo_.at = at;
        limbo_.tick = ballTick_;
    }
}

void PalaScene::netPoint(int loser, Why why, const Vec3& at, u32 tick) {
    online::Event e;
    e.kind = online::EV_POINT;
    e.n = (u16)(chain_ + 1);
    e.tick = tick;
    e.player = (u8)token_;
    e.loser = (u8)loser;
    e.why = why;
    e.pos[0] = at.x, e.pos[1] = at.y, e.pos[2] = at.z;
    const int win = otherTeam(loser);
    int next[2] = {nextServer_[0], nextServer_[1]}, srv = server_;
    if (team(srv) != win) {  // (lo mismo que finishPoint)
        srv = member(win, doubles_ ? next[win] : 0);
        next[win] ^= 1;
    }
    for (int t = 0; t < 2; t++) e.score[t] = (u8)(teamScore_[t] + (t == win));
    e.server = e.next = (u8)srv;
    e.nextServer = (u8)((next[0] & 1) | (next[1] & 1) << 1);
    e.rally = (u16)rallyHits_;
    e.longest = (u16)(rallyHits_ > longestRally_ ? rallyHits_ : longestRally_);
    for (int k = 0; k < n_; k++) e.greats[k] = (u8)pl_[k].greats, e.biparetas[k] = (u8)pl_[k].biparetas;
    netPut(e);
}

// --- saque ---
void PalaScene::netServe(int i) {
    online::Event e;
    e.kind = online::EV_SERVE;
    e.n = (u16)(chain_ + 1);
    e.tick = serveTick_ = tick_;
    e.player = e.next = (u8)i;
    const Vec3& at = pl_[i].pel.pos;
    e.pos[0] = at.x, e.pos[1] = at.y, e.pos[2] = at.z;
    netPut(e);
}

void PalaScene::netDrop(int i) {
    if (dropSent_ || state_ != ST_SERVE || !myTurn(i) || nWait_ || serveT_ < SERVE_RUN_T - ONLINE_DROP_LEAD) return;
    dropSent_ = true;
    online::Event e;
    e.kind = online::EV_BALL;
    e.flags = online::F_DROP;
    e.n = (u16)(chain_ + 1);
    e.tick = serveTick_ + (u32)(SERVE_RUN_T * online::TICKS);
    if ((s32)(e.tick - tick_) < 1) e.tick = tick_ + 1;
    e.player = e.next = (u8)i;
    // Va corriendo a velocidad constante: se sabe dónde estará al soltarla
    const Vec3 at = pl_[i].pel.dropPoint() + Vec3(0, 0, -SERVE_RUN_V * (e.tick - tick_) / (float)online::TICKS);
    e.pos[0] = at.x, e.pos[1] = at.y, e.pos[2] = at.z;
    for (int k = 0; k < n_; k++) e.greats[k] = (u8)pl_[k].greats, e.biparetas[k] = (u8)pl_[k].biparetas;
    netPut(e);
}

// --- golpe ---
// Si la pelota aún tiene que llegar a su lado, el golpe se decide y se manda ya, con el paso en el que saldrá: a las otras
// consolas les llega antes de que ocurra
bool PalaScene::netHit(int i, const HitInfo& h) {
    const bool better = hitN_ && hitN_ == chain_ && hitBy_ == i && nWait_ && wait_[nWait_ - 1].n == hitN_;
    if (!better && (!myTurn(i) || nWait_)) return false;
    Ball b = ball_;
    u32 t = ballTick_;
    if (h.tau > 0.02f) {
        for (int s = (int)(h.tau * online::TICKS + 0.5f); s > 0; s--) {
            BallEvent ev[4];
            const int k = b.stepN(1, ev, 4);
            t++;
            for (int q = 0; q < k; q++)
                if (judge(ev[q], b.drop, serving_).why != WHY_NONE) return false;  // no le da tiempo
        }
        if (!b.hittable()) return false;
    }
    const float heat = heat_;
    online::Event e = makeShot(i, h, b.pos);
    heat_ = heat;  // (lo pone launch cuando salga)
    // Quién irá a por ella, y si va a ser falta antes de llegar a nadie
    static BallPath keep;
    keep = path_;
    const Ball was = ball_;
    b.vel = vecOf(e.vel);
    b.needFrontis = true;
    b.bounces = 0;
    b.drop = b.rolling = false;
    ball_ = b;
    path_.predict(ball_, 4.5f, 0);
    e.next = (u8)pickHitter(otherTeam(team(i)));
    ball_ = was;
    path_ = keep;
    for (int s = 0; s < 6 * online::TICKS && b.needFrontis; s++) {
        BallEvent ev[4];
        const int k = b.stepN(1, ev, 4);
        for (int q = 0; q < k; q++)
            if (judge(ev[q], false, e.flags & online::F_SERVE).why != WHY_NONE) e.flags |= online::F_DOOMED, e.next = (u8)i;
        if (e.flags & online::F_DOOMED) break;
    }
    e.tick = t;
    e.n = better ? chain_ : (u16)(chain_ + 1);
    e.rev = better ? (u8)(hitRev_ + 1) : 0;
    const Player& p = pl_[i];
    e.px = p.pel.pos.x, e.pz = p.pel.pos.z;
    e.height = h.at.y;
    e.side = h.ballSide < 0 ? -1 : 1;
    e.rally = (u16)(rallyHits_ + 1);
    for (int k = 0; k < n_; k++) {
        e.greats[k] = (u8)(pl_[k].greats + (k == i && (e.flags & online::F_GREAT)));
        e.biparetas[k] = (u8)(pl_[k].biparetas + (k == i && (e.flags & online::F_BIPARETA)));
    }
    hitN_ = e.n;
    hitRev_ = e.rev;
    hitBy_ = i;
    hitInfo_ = h;
    hitTry_ = p.guideTry;
    netPut(e);
    return true;
}

// --- "Nirea!" ---
void PalaScene::askClaim(int i, bool early) {
    online::ClaimAsk a;
    a.slot = (u8)i;
    a.n = early ? 0 : ballN_;
    online::relay(&a, sizeof(a));
}
void PalaScene::grantClaim(int i) {
    if (!claimable(i) || !myTurn(teamHitter_) || token_ != teamHitter_ || nWait_) return;
    online::Event e;
    e.kind = online::EV_CLAIM;
    e.n = (u16)(chain_ + 1);
    e.tick = tick_;
    e.player = (u8)teamHitter_;
    e.next = (u8)i;
    netPut(e);
}
void PalaScene::takeClaim(int i) {
    Player &p = pl_[i], &mate = pl_[teamHitter_];
    path_.predict(ball_, 4.5f, sinceBounce_);
    p.nCh = p.guideTry = 0;
    p.firstGone = p.guideDone = false;
    planGuide(i);
    mate.nCh = mate.guideTry = 0;
    mate.firstGone = mate.guideDone = false;
    mate.botPlanned = mate.botStarted = mate.botDone = false;
    teamHitter_ = i;
    addLabel(txt::MINE, p.pel.pos + Vec3(0, 2.7f, 0), WII_P_COLORS[p.col]);
    audio::play(SFX_MOVE, 0.6f, 1.5f);
}

// --- lo que llega ---
void PalaScene::netInbox() {
    static online::In in;
    while (online::receive(in)) {
        if (state_ == ST_FINISH || state_ == ST_RESULTS) continue;
        switch (in.kind) {
            case online::IN_RESYNC: netReset(); break;
            case online::IN_EVENT: {
                const online::Event& e = in.ev;
                if (e.player >= n_ || e.next >= n_) break;
                const bool again = e.n == chain_ && e.kind == online::EV_BALL && (ballN_ == e.n ? e.rev > ballRev_ : nWait_ && e.rev > wait_[nWait_ - 1].rev);
                if (!fresh_ && !again && e.n != (u16)(chain_ + 1)) break;  // ya la tenía
                fresh_ = false;
                chain_ = e.n;
                token_ = e.next;
                netQueue(e);
                if (syncing_) netRun((s32)(e.tick - tick_) < 0 ? e.tick : tick_);
                break;
            }
            case online::IN_SYNCED:
                syncing_ = fresh_ = false;
                if (rally_ && !ball_.drop)  // seguía el mismo peloteo: cada uno donde estaba
                    for (int i = 0; i < n_; i++) pl_[i].pel.pos = keepPos_[i];
                if (ballN_ && ballN_ == chain_ && rally_ && !ball_.drop) netRun(tick_);
                netResume();
                break;
            case online::IN_OWNER:
                if (in.slot >= n_) break;
                info_.owner[in.slot] = in.from;
                netOwners();
                if (!syncing_) netResume();
                break;
            case online::IN_GIVE:
                if (in.slot >= n_ || info_.owner[in.slot] != info_.me) break;
                giving_[in.slot] = true;
                break;
            case online::IN_RELAY: {
                const int s = in.data[1];
                if (s >= n_ || info_.owner[s] != in.from || !pl_[s].remote) break;
                Player& p = pl_[s];
                if (in.data[0] == online::R_POSE) {
                    online::Pose q;
                    memcpy(&q, in.data, sizeof(q));
                    const float v[6] = {q.x, q.z, q.vx, q.vz, q.aim, q.aimH};
                    bool ok = (s32)(q.tick - resetTick_) >= 0 && q.type <= SHOT_LONG;
                    for (float f : v) ok = ok && fabsf(f) < 100;
                    if (ok) p.net = q, p.posed = true;
                } else if (in.data[0] == online::R_SWING) {
                    online::Swing q;
                    memcpy(&q, in.data, sizeof(q));
                    if (!(fabsf(q.height) < 20 && q.contactIn < 2 && q.strength >= 0 && q.strength <= 1.5f)) break;
                    const float age = (s32)(tick_ - q.tick) / (float)online::TICKS;
                    p.pel.swing(q.side < 0 ? -1 : 1, q.height, fmaxf(q.contactIn - age, 0.02f), q.strength, q.restart);
                } else if (in.data[0] == online::R_CLAIM) {
                    online::ClaimAsk q;
                    memcpy(&q, in.data, sizeof(q));
                    if (q.n == 0 && mustTeam_ != team(s)) p.claimT = CLAIM_EARLY_T;
                    else if (q.n && q.n == ballN_) grantClaim(s);
                }
                break;
            }
            default: break;
        }
    }
    // Devolver un jugador a quien ha vuelto: solo entre tantos
    for (int i = 0; i < n_; i++) {
        if (!giving_[i]) continue;
        const bool calm = state_ == ST_POINT || state_ == ST_INTRO || (state_ == ST_SERVE && serveT_ < 0);
        if (pl_[i].remote) giving_[i] = false;
        else if (calm && !nWait_ && !syncing_) {
            giving_[i] = false;
            pl_[i].released = true;  // desde ya no juega aquí: lo que mandara estaría fuera de turno
            online::giveBack(i);
        }
    }
}

// El turno ha caído en esta consola con la jugada a medias: rematar lo que su dueño no llegó a decir
void PalaScene::netResume() {
    if (!myTurn(token_) || nWait_) return;
    if (limbo_.on) {
        netPoint(limbo_.loser, limbo_.why, limbo_.at, limbo_.tick);
    } else if (rally_ && ballN_ == chain_ && ball_.needFrontis && hitter_ == token_) {
        online::Event e;
        e.flags = online::F_DOOMED;
        e.n = chain_;
        e.player = (u8)token_;
        netDoomed(e);
    }
}

// --- cada frame ---
bool PalaScene::netTick(float& dt, u32 down) {
    if (!matchOver() && online::phase() != online::MATCH) {  // el partido ya no existe (o se ha salido)
        input::stopRumble();
        if (!scenes::transitioning()) scenes::go(makeOnlineScene());
        return false;
    }
    if (matchOver()) {  // acabado: la fiesta ya no necesita el reloj de todos
        if (online::phase() == online::MATCH && online::match().id != info_.id) {  // han empezado otro
            if (!scenes::transitioning()) scenes::go(makeOnlineScene());
            return false;
        }
        online::alive(true);
        netInbox();
        lastNow_ += dt * online::TICKS;
        tick_ = (u32)lastNow_;
        return true;
    }
    if (paused_) {
        if (sure_.open) {
            if (sure_.update(dt, down) == 1) {
                online::leaveAll();
                scenes::go(makeMainMenu());
                return false;
            }
        } else {
            const int r = pauseMenu_.update(dt, down);
            if (r == 0 || r == -2 || (down & WPAD_BUTTON_PLUS)) paused_ = false;
            else if (r == 1) sure_.ask(3);
        }
    } else if (down & WPAD_BUTTON_PLUS) {
        paused_ = true;
        pauseMenu_ = ui::ListMenu();
        pauseMenu_.count = 2;
        input::stopRumble();
        audio::play(SFX_OK, 0.6f);
    }
    online::alive(!paused_ && !missing() && !needsNunchuk());

    const double now = online::now();
    const float step = (float)((now - lastNow_) / online::TICKS);
    lastNow_ = now;
    tick_ = (u32)now;
    netInbox();
#ifdef ONLINE_AUTO
    if (!syncing_ && ++digestF_ % 15 == 0) {  // comprobación: por qué instante va esta pantalla y con qué marcador
        struct { u8 kind, a; u16 b; u32 tick; } d = {2, (u8)teamScore_[0], (u16)teamScore_[1], tick_};
        online::digest(&d, sizeof(d));
    }
#endif
    if (serveT_ >= 0) serveT_ = fmaxf(0.0f, (s32)(tick_ - serveTick_) / (float)online::TICKS);
    dt = clampv(step, 0.0f, 0.1f);
    if (dt <= 0) fronton_.update(1.0f / 60), input::stopRumble();
    return true;
}

void PalaScene::swing(int i, int side, float height, float contactIn, float strength, bool restart) {
    pl_[i].pel.swing(side, height, contactIn, strength, restart);
    if (!net_ || pl_[i].remote) return;
    online::Swing s;
    s.slot = (u8)i;
    s.side = (s8)side;
    s.restart = restart;
    s.tick = tick_;
    s.height = height;
    s.contactIn = contactIn;
    s.strength = strength;
    online::relay(&s, sizeof(s));
}

void PalaScene::sendPoses(float dt) {
    poseT_ -= dt;
    if (poseT_ > 0 || matchOver()) return;
    poseT_ = ONLINE_POSE_EVERY;
    for (int i = 0; i < n_; i++) {
        const Player& p = pl_[i];
        if (p.remote) continue;
        online::Pose q;
        q.slot = (u8)i;
        q.type = (u8)p.ctl.type;
        q.tick = tick_;
        q.x = p.pel.pos.x, q.z = p.pel.pos.z;
        q.vx = p.pel.vel.x, q.vz = p.pel.vel.z;
        q.aim = p.aimTarget;
        q.aimH = p.aimH;
        online::relay(&q, sizeof(q));
    }
}

// Uno de otra consola: por donde va según lo último que se sabe (posición + velocidad × retraso)
void PalaScene::followNet(int i, float dt) {
    Player& p = pl_[i];
    const int type = p.ctl.type;
    p.ctl = Ctl();
    p.ctl.type = type;
    if (!p.posed) {
        p.pel.vel = Vec3();
        return;
    }
    const float age = clampv((s32)(tick_ - p.net.tick) / (float)online::TICKS, 0.0f, ONLINE_POSE_AHEAD);
    p.ctl.type = p.net.type;
    p.aimTarget = clampv(p.net.aim, AIM_MIN, AIM_MAX);
    p.pel.vel = Vec3(p.net.vx, 0, p.net.vz);
    Vec3 off = Vec3(p.net.x + p.net.vx * age, 0, p.net.z + p.net.vz * age) - p.pel.pos;
    off.y = 0;
    p.pel.pos += off * (length(off) > 4.0f ? 1.0f : 1.0f - expf(-ONLINE_POSE_RATE * dt));
}

// Aviso de que el partido está parado, y por quién
void PalaScene::drawNet() {
    int who, left;
    if (paused_ || matchOver() || !online::waiting(&who, &left)) {
        waitShown_ = 0;
        return;
    }
    if (++waitShown_ < 12) return;  // los cortes de nada no se anuncian
    const float W = gfx::screenW(), w = 440, h = 112, x = W / 2 - w / 2, y = 176;
    char line[96];
    const char* title = txt::ONLINE_WAIT;
    if (who == info_.me) {
        title = txt::ONLINE_LOST;
        snprintf(line, sizeof(line), "%s", txt::ONLINE_RETRY);
    } else {
        int n = 0;
        line[0] = 0;
        for (int i = 0; i < n_; i++)
            if (info_.home[i] == who) n += snprintf(line + n, sizeof(line) - n, "%s%s", n ? ", " : "", pl_[i].prof->name);
        if (left > 0) snprintf(line + n, sizeof(line) - n, txt::ONLINE_CPU_IN, left);
    }
    ui::panel(x, y, w, h);
    font::draw(title, W / 2, y + 20, font::fit(title, 30, w - 40), UI_BLUE_DARK, UI_WHITE, ALIGN_CENTER);
    font::plain(line, W / 2, y + 66, font::fit(line, 22, w - 40), UI_TEXT, ALIGN_CENTER);
}
