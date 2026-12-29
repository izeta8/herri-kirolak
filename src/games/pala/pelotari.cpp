#include "games/pala/pelotari.h"
#include "engine/tuning.h"

static Mesh s_pala, s_palaMarks;

// Paleta de madera de la foto del usuario (m, desde la mano hacia la punta): mango con talón, cuello que se va abriendo y
// cabeza redonda con agujeros
static const float PALA_END = -0.11f, PALA_TIP = 0.47f;
static const float PALA_MID = 0.34f;      // centro de la cabeza
static const float PALA_HEAD_R = 0.086f;
static const float PALA_T = 0.012f;       // medio grueso
static const float MARKS_MIN_PX = 90.0f;  // píxeles por metro (portada: ~115): más lejos, agujeros y sello serían de ~1 px y parpadearían
static const float FOLLOW_TIME = 0.32f;   // del impacto al final del golpe
static const float THETA_BACK = -1.45f;   // pala atrás (preparada)
static const float THETA_CONTACT = 0.1f;  // a la altura de la pelota, un poco por delante
static const float THETA_END = 2.1f;      // final del golpe, cruzada por delante del cuerpo
static const float THETA_REST = 1.15f;    // en reposo, delante
static const float ARM = 0.42f;           // del hombro a la mano
static const float DROP_TIME = 0.35f;
// Piernas del cuerpo de Resort (m): muslo y espinilla, para saber cuánto baja la cadera al doblarlas
static const float THIGH = 2.13f * tuning::MII_BODY_UNIT, SHIN = 1.75f * tuning::MII_BODY_UNIT;

static void buildPala() {
    if (s_pala.valid()) return;
    MeshBuilder b;
    const Color wood = rgba(0xF2, 0xC8, 0x8A), edge = rgba(0xCC, 0x86, 0x54);
    // Contorno por filas: y, borde izquierdo y derecho. La cara plana (plano XY) golpea con +Z
    struct Row { float y, l, r; };
    static const Row LOW[] = {
        {PALA_END, -0.022f, 0.048f},        {PALA_END + 0.012f, -0.024f, 0.056f}, {PALA_END + 0.028f, -0.024f, 0.052f},
        {PALA_END + 0.042f, -0.023f, 0.034f}, {PALA_END + 0.058f, -0.022f, 0.024f}, {0.02f, -0.022f, 0.022f},
        {0.09f, -0.025f, 0.025f},           {0.16f, -0.033f, 0.033f},             {0.22f, -0.047f, 0.047f},
        {0.27f, -0.064f, 0.064f},           {0.32f, -0.079f, 0.079f},             {0.355f, -0.085f, 0.085f}};
    std::vector<Row> rows(LOW, LOW + sizeof(LOW) / sizeof(LOW[0]));
    const float cy = PALA_TIP - PALA_HEAD_R;
    for (int i = 0; i <= 7; i++) {  // la punta, media circunferencia
        const float a = i * PI / 14;
        const float w = fmaxf(PALA_HEAD_R * cosf(a), 0.001f);
        rows.push_back({cy + PALA_HEAD_R * sinf(a), -w, w});
    }
    // Contorno cerrado: sube por la derecha y baja por la izquierda
    std::vector<Vec3> out;
    for (size_t i = 0; i < rows.size(); i++) out.push_back(Vec3(rows[i].r, rows[i].y, 0));
    for (size_t i = rows.size(); i-- > 0;) out.push_back(Vec3(rows[i].l, rows[i].y, 0));
    const int N = (int)out.size();
    std::vector<Vec3> in(N), dirs(N);
    for (int i = 0; i < N; i++) {
        const Vec3 d = normalize(out[(i + 1) % N] - out[(i + N - 1) % N]);
        dirs[i] = Vec3(d.y, -d.x, 0);  // hacia fuera
        in[i] = out[i] - dirs[i] * 0.005f;
    }
    const int R = (int)rows.size();
    for (int side = -1; side <= 1; side += 2) {
        const Vec3 n(0, 0, side), z(0, 0, side * PALA_T), zb(0, 0, side * PALA_T * 0.55f);
        for (int i = 0; i + 1 < R; i++)
            b.quad(in[N - 1 - i] + z, in[i] + z, in[i + 1] + z, in[N - 2 - i] + z, wood, n);
        for (int i = 0; i < N; i++) {  // canto redondeado
            const int j = (i + 1) % N;
            b.quad(in[i] + z, in[j] + z, out[j] + zb, out[i] + zb, mixColor(wood, edge, 0.45f), dirs[i] + dirs[j] + n);
        }
    }
    const Vec3 e(0, 0, PALA_T * 0.55f);
    for (int i = 0; i < N; i++) {
        const int j = (i + 1) % N;
        b.quad(out[i] - e, out[j] - e, out[j] + e, out[i] + e, edge, dirs[i] + dirs[j]);
    }
    b.build(s_pala);

    // Agujeros y sello verde (dibujo propio, sin la marca de la foto), por las dos caras
    MeshBuilder m;
    const Color hole = rgba(0x8E, 0x5C, 0x38), green = rgba(0x1E, 0x9A, 0x74);
    static const float HOLES[][2] = {{-0.022f, 0.062f}, {0.022f, 0.062f}, {-0.05f, 0.03f}, {0, 0.032f},  {0.05f, 0.03f},   {-0.025f, 0.002f},
                                     {0.025f, 0.002f},  {-0.052f, -0.026f}, {0, -0.028f}, {0.052f, -0.026f}, {-0.026f, -0.056f}, {0.026f, -0.056f}};
    for (int side = -1; side <= 1; side += 2) {
        const Vec3 n(0, 0, side);
        const float z = side * (PALA_T + 0.0012f);
        auto oval = [&](float y, float rx, float ry, float inner, Color c) {
            const int K = 14;
            for (int k = 0; k < K; k++) {
                const float a0 = k * 2 * PI / K, a1 = (k + 1) * 2 * PI / K;
                const Vec3 o0(cosf(a0) * rx, y + sinf(a0) * ry, z), o1(cosf(a1) * rx, y + sinf(a1) * ry, z);
                const Vec3 i0(cosf(a0) * rx * inner, y + sinf(a0) * ry * inner, z), i1(cosf(a1) * rx * inner, y + sinf(a1) * ry * inner, z);
                b.quad(i0, o0, o1, i1, c, n);
            }
        };
        b.clear();
        oval(0.225f, 0.03f, 0.021f, 0.8f, green);
        oval(0.231f, 0.008f, 0.009f, 0.0f, green);
        b.box(Vec3(0, 0.217f, z), Vec3(0.0025f, 0.009f, 0.0003f), green);
        m.v.insert(m.v.end(), b.v.begin(), b.v.end());
        for (const float* h : HOLES) {
            const Vec3 c(h[0], cy + h[1] - 0.012f, z);
            for (int k = 0; k < 8; k++) {
                const float a0 = k * PI / 4, a1 = (k + 1) * PI / 4;
                m.tri(c, c + Vec3(cosf(a0), sinf(a0), 0) * 0.0078f, c + Vec3(cosf(a1), sinf(a1), 0) * 0.0078f, hole, n);
            }
        }
    }
    m.build(s_palaMarks);
}

void Pelotari::setup(const Appearance& look) {
    buildPala();
    look_ = look;
}

void Pelotari::prepare(int side, float height, float amount) {
    if (swingT_ < 0) side_ = side;
    if (swingT_ < 0) height_ = height;
    prepTarget_ = amount;
}

void Pelotari::swing(int side, float height, float contactIn, float strength, bool restart) {
    if (beforeContact()) {  // ya va hacia la pelota: solo se ajusta cuándo llega
        contactAt_ = swingT_ + clampv(contactIn, 0.02f, 0.3f);
        height_ = height;
        strength_ = fmaxf(strength_, strength);
        return;
    }
    if (!restart && swingT_ >= 0 && swingT_ < contactAt_ + FOLLOW_TIME * 0.5f) return;
    side_ = side;
    height_ = height;
    strength_ = strength;
    swingT_ = 0;
    contactAt_ = clampv(contactIn, 0.03f, 0.3f);
    thetaFrom_ = fminf(theta_, THETA_BACK * 0.6f);
}

void Pelotari::dropBall() {
    dropT_ = 0;
    carry_ = -1;
}

Vec3 Pelotari::dropPoint() const { return pos + Vec3(0.55f, tuning::DROP_Y, -0.2f); }

void Pelotari::update(float dt) {
    time_ += dt;
    moodT_ += dt;
    Vec3 hv(vel.x, 0, vel.z);
    float speed = length(hv);
    run_ = approach(run_, clampv(speed / tuning::PLAYER_SPEED, 0.0f, 1.0f), 10, dt);
    runPhase_ += dt * (5.0f + 9.0f * run_);
    prep_ = approach(prep_, prepTarget_, 10, dt);
    plant_ = approach(plant_, planted_ ? 1.0f : 0.0f, 12, dt);
    // Mira al frontis, pero el cuerpo se gira un poco hacia donde corre de lado
    float wantYaw = face_ - clampv(vel.x / tuning::PLAYER_SPEED, -1.0f, 1.0f) * 0.5f * (1 - plant_);
    if (swingT_ >= 0) wantYaw = face_;
    yaw_ = approach(yaw_, wantYaw, 8, dt);

    if (swingT_ >= 0) {
        swingT_ += dt;
        if (swingT_ < contactAt_) {
            float k = swingT_ / contactAt_;
            theta_ = lerpf(thetaFrom_, THETA_CONTACT, k * k);  // acelera hacia la pelota
        } else {
            float k = (swingT_ - contactAt_) / FOLLOW_TIME;
            theta_ = lerpf(THETA_CONTACT, THETA_END, easeOutCubic(k));
            if (k >= 1.0f) {
                swingT_ = -1;
                prep_ = 0;
            }
        }
    } else {
        theta_ = approach(theta_, lerpf(THETA_REST, THETA_BACK, prep_), 12, dt);
    }
    if (dropT_ >= 0) {
        dropT_ += dt;
        if (dropT_ > DROP_TIME) dropT_ = -1;
    }
    // Saltitos: celebrar, golpe fuerte (justo después del impacto) y el botecito de la espera
    float hopSwing = swingT_ > contactAt_ && strength_ > 0.7f ? sinf(PI * clampv((swingT_ - contactAt_) / 0.3f, 0.0f, 1.0f)) * 0.06f : 0;
    float split = 0;
    if (splitT_ >= 0) {
        splitT_ += dt;
        split = sinf(PI * clampv(splitT_ / 0.28f, 0.0f, 1.0f)) * 0.09f;
        if (splitT_ > 0.28f) splitT_ = -1;
    }
    if (mood_ == MOOD_HAPPY) hop_ = fabsf(sinf(moodT_ * 7.0f)) * 0.28f;
    else hop_ = hopSwing + split + fabsf(sinf(runPhase_)) * 0.04f * run_;
    blinkT_ -= dt;
    if (blinkT_ < -0.12f) blinkT_ = frand(1.5f, 4.0f);
}

void Pelotari::computePose(CharacterPose& pose, Xf& palaXf) {
    bool happy = mood_ == MOOD_HAPPY, sad = mood_ == MOOD_SAD;
    float swingK = swingT_ >= 0 ? clampv(swingT_ / (contactAt_ + FOLLOW_TIME), 0.0f, 1.0f) : 0;
    // Giro del cuerpo: atrás al preparar, adelante en el golpe
    float twist = (swingT_ >= 0 ? clampv(theta_ * 0.8f, -1.1f, 1.2f) : -prep_ * 0.9f) * 0.35f * side_;

    // Piernas: carrera, espera flexionada, plantado (más agachado), paso adelante al golpear
    float idle = 1 - run_;
    float bounce = sinf(time_ * 5.0f) * 0.04f * idle * (1 - plant_);
    float crouch = 0.18f + 0.22f * plant_ + 0.12f * prep_ + bounce + (sad ? 0.1f : 0);
    float legL = crouch * 0.6f, legR = crouch * 0.6f, kneeL = crouch * 1.4f, kneeR = crouch * 1.4f;
    float s = sinf(runPhase_), c = cosf(runPhase_);
    legL += s * 0.75f * run_;
    legR -= s * 0.75f * run_;
    kneeL += fmaxf(0.0f, -c) * 1.1f * run_;
    kneeR += fmaxf(0.0f, c) * 1.1f * run_;
    if (swingT_ >= 0) {
        // Paso: la pierna del lado contrario a la pala va adelante en el golpe
        float step = sinf(PI * swingK) * 0.45f;
        if (side_ > 0) { legL += step; legR -= step * 0.4f; }
        else { legR += step; legL -= step * 0.4f; }
    }
    if (air_ > 0.01f) { kneeL += 0.9f * air_; kneeR += 1.2f * air_; legL += 0.9f * air_; legR += 0.4f * air_; }
    if (happy && hop_ > 0.05f) { kneeL += 0.9f; kneeR += 0.9f; legL += 0.5f; legR += 0.5f; }
    auto drop = [](float a, float k) { return THIGH * (1 - cosf(a)) + SHIN * (1 - cosf(k - a)); };
    float hipDrop = fminf(drop(legL, kneeL), drop(legR, kneeR));
    hipDrop *= 1 - air_;
    if (happy && hop_ > 0.05f) hipDrop = 0;  // en el aire, las piernas recogidas no bajan el cuerpo

    pose.pos = pos + Vec3(0, hop_ - hipDrop, 0);
    pose.yaw = yaw_ + twist;
    pose.lean = 0.1f + 0.22f * run_ + 0.1f * plant_ + (height_ - pos.y < 0.6f ? 0.2f : 0) + (sad ? 0.25f : 0) - (happy ? 0.12f : 0);
    pose.side = -side_ * 0.07f * prep_;
    pose.headPitch = happy ? -0.3f : sad ? 0.45f : -0.08f;
    pose.blink = blinkT_ < 0 || (sad && moodT_ > 0.3f);
    pose.legL = legL;
    pose.legR = legR;
    pose.kneeL = kneeL;
    pose.kneeR = kneeR;

    Xf root = Xf().translate(pose.pos).rotateY(pose.yaw);
    // En el espacio del personaje: delante = +Z, su derecha = -X
    Vec3 fwd(0, 0, 1), sideDir(side_ > 0 ? -1.0f : 1.0f, 0, 0);
    float hy = clampv(height_ - pose.pos.y, 0.3f, 2.0f);
    float handY = lerpf(0.8f, hy, swingT_ >= 0 ? 1.0f : prep_);
    Vec3 shoulder = sideDir * 0.16f + Vec3(0, tuning::MII_BODY_UNIT * 9.25f, 0);
    Vec3 radial = sideDir * cosf(theta_) + fwd * sinf(theta_);
    Vec3 tangent = normalize(sideDir * -sinf(theta_) + fwd * cosf(theta_));
    Vec3 hand = shoulder + radial * ARM;
    hand.y = handY;
    // La hoja sale hacia fuera y hacia arriba; la cara mira hacia donde va el golpe
    // en reposo, más levantada (lista); al prepararla atrás, más plana
    float upK = swingT_ >= 0 ? 0.5f : lerpf(1.1f, 0.3f, prep_);
    Vec3 axis = normalize(radial * 0.8f + Vec3(0, upK, 0));
    if (happy) {
        hand = Vec3(-0.22f, 1.35f + 0.08f * sinf(moodT_ * 7), 0.12f);
        axis = normalize(Vec3(-0.2f, 1, 0.1f));
        tangent = Vec3(0, 0, 1);
    } else if (sad) {
        hand = Vec3(-0.25f, 0.45f, 0.1f);
        axis = normalize(Vec3(-0.1f, -1, 0.3f));
        tangent = Vec3(0, 0, 1);
    }
    Vec3 normal = normalize(tangent - axis * dot(tangent, axis));
    palaXf = root * Xf::fromBasis(hand, cross(axis, normal), axis, normal);
    pose.handR = root.apply(hand);
    tip_ = palaXf.apply(Vec3(0, PALA_TIP, 0));
    mid_ = palaXf.apply(Vec3(0, PALA_MID, 0));

    // Mano izquierda: suelta la pelota en el saque; corriendo, braceo; si no, por delante del cuerpo
    Vec3 handL(0.24f, 0.78f + 0.06f * s * run_, 0.16f + 0.12f * s * run_);
    if (swingT_ >= 0) handL = Vec3(0.3f, 0.85f, 0.25f - 0.2f * swingK);  // equilibrio
    if (carry_ >= 0) handL = lerpv(Vec3(0.14f, 0.92f, 0.32f), Xf().rotateY(-pose.yaw).apply(dropPoint() - pose.pos), smooth01(carry_));
    if (dropT_ >= 0) handL = Xf().rotateY(-pose.yaw).apply(dropPoint() - pose.pos) + Vec3(0, 0.05f * (1 - dropT_ / DROP_TIME), 0);
    if (happy) handL = Vec3(0.26f, 1.3f + 0.08f * sinf(moodT_ * 7 + 1), 0.1f);
    if (sad) handL = Vec3(0.22f, 0.5f, 0.1f);
    pose.handL = root.apply(handL);
    ballHand_ = root.apply(handL + Vec3(0, 0.09f, 0.05f));
}

void Pelotari::draw() {
    CharacterModel* model = characterCache(look_);  // en cada frame (ver characterCache)
    if (!model) return;
    CharacterPose pose;
    Xf palaXf;
    computePose(pose, palaXf);
    drawCharacter(*model, pose);
    gfx::drawMesh(s_pala, palaXf);
    float x0, y0, x1, y1;
    if (gfx::project(pos, x0, y0) && gfx::project(pos + Vec3(0, 1, 0), x1, y1) && y0 - y1 > MARKS_MIN_PX) gfx::drawMesh(s_palaMarks, palaXf);
}
