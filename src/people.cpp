#include "people.h"

enum { PEL, CHE, HEA, ULA, FLA, URA, FRA, TL, SL, FL, TR, SR, FR, BONES };

Look lookFor(uint32_t seed) {
    static const uint32_t shirts[] = {0xE8735A, 0x2F9C95, 0xE3A93B, 0x3D5A9E, 0xF1E6D0, 0x8A5A7A, 0x5E8A57, 0xD9A0A0, 0x7D9CC0, 0xB8443A, 0x46515C, 0xC9A66B};
    static const uint32_t trousers[] = {0x3A4A63, 0x5B4A3E, 0x2E3740, 0x7A6A54, 0x4F6B66, 0x8A7F70, 0x2B3E57};
    static const uint32_t skins[] = {0xF2CDB0, 0xE4B490, 0xC98F66, 0xA66E48, 0x7D4F33, 0x5C3826, 0xEBC19C};
    static const uint32_t hairs[] = {0x2A211C, 0x4B3324, 0x7A4E2B, 0xB9853F, 0x9C9A96, 0x8C3B22, 0x17171B, 0xD9C7A0};
    Rng r(seed); Look l;
    l.shirt = shirts[r.i(12)]; l.trousers = trousers[r.i(7)]; l.skin = skins[r.i(7)]; l.hair = hairs[r.i(8)]; l.accent = shirts[r.i(12)];
    l.hairMesh = r.i(6); l.wide = r.chance(.3f); l.beard = l.hairMesh != 1 && l.hairMesh != 2 && r.chance(.3f); l.glasses = r.chance(.22f); l.skirt = (l.hairMesh == 1 || l.hairMesh == 2 || l.hairMesh == 5) && r.chance(.45f); l.scarf = r.chance(.22f); l.apron = false; l.height = r.range(.92f, 1.07f);
    return l;
}

void People::init(const Renderer& r) {
    body[0] = r.mesh("ch_body"); body[1] = r.mesh("ch_body_wide"); head = r.mesh("ch_head");
    const char* h[] = {"hair_short", "hair_bun", "hair_bob", "hair_curly", "hair_beanie", "hair_sunhat"};
    for (int i = 0; i < 6; i++) hair[i] = r.mesh(h[i]);
    beard = r.mesh("beard"); glasses = r.mesh("glasses"); skirt = r.mesh("skirt"); scarf = r.mesh("scarf"); apron = r.mesh("apron");
}

mat4 People::add(DrawList& out, const Look& l, vec3 pos, float yaw, const Pose& p) const {
    const float w = l.wide ? 1.16f : 1.f, sx = .195f * w, lx = .088f * w;
    float a = p.phase * 2 * PI / 1.25f, m = p.moving ? 1.f : 0.f, s = std::sin(a), breathe = std::sin(p.t * 1.7f);
    auto about = [](vec3 j, const mat4& r) { return mat4::translate(j) * r * mat4::translate(j * -1); };
    mat4 b[BONES];
    float bob = m * std::fabs(std::cos(a)) * .022f - m * .012f;
    b[PEL] = mat4::translate({0, p.sit ? -.42f : bob, 0}) * about({0, .92f, 0}, mat4::rotY(m * s * .09f));
    b[CHE] = b[PEL] * about({0, 1.0f, 0}, mat4::rotX(m * .05f + (p.carry ? -.05f : 0) + p.reach * .10f) * mat4::rotY(-m * s * .16f) * mat4::rotZ(m * std::cos(a) * .015f + (1 - m) * std::sin(p.t * .6f) * .012f));
    b[HEA] = b[CHE] * about({0, 1.44f, 0}, mat4::rotY(p.headYaw + m * s * .07f + (1 - m) * std::sin(p.t * .43f) * .16f) * mat4::rotX(-p.headPitch + breathe * .012f + (p.work ? .22f : 0)));
    float armL = m * s * .55f, armR = -m * s * .55f, elL = -m * (.35f + .25f * std::max(0.f, -s)) - .10f, elR = -m * (.35f + .25f * std::max(0.f, s)) - .10f, out_ = .05f + breathe * .006f;
    if (p.carry) { armL = armR = -.62f + m * std::fabs(s) * .03f; elL = elR = -1.02f; out_ = -.04f; }
    if (p.work) { armL = -.75f + std::sin(p.t * 5.2f) * .22f; armR = -.75f + std::sin(p.t * 5.2f + 1.9f) * .22f; elL = elR = -.85f; }
    if (p.reach > 0) { armR = mixf(armR, -1.45f, p.reach); elR = mixf(elR, -.25f, p.reach); }
    if (p.sit) { armL = armR = -1.05f; elL = elR = -.35f; }
    b[ULA] = b[CHE] * about({sx, 1.345f, 0}, mat4::rotX(armL) * mat4::rotZ(out_)); b[FLA] = b[ULA] * about({sx + .03f, 1.09f, 0}, mat4::rotX(elL));
    b[URA] = b[CHE] * about({-sx, 1.345f, 0}, mat4::rotX(armR) * mat4::rotZ(-out_)); b[FRA] = b[URA] * about({-sx - .03f, 1.09f, 0}, mat4::rotX(elR));
    auto leg = [&](int T, float side, float sw, float cw) {
        float th = -m * sw * .52f - m * .06f, kn = m * (.12f + .95f * std::max(0.f, cw) * .75f);
        if (p.sit) { th = -1.42f; kn = 1.35f; }
        b[T] = b[PEL] * about({side * lx, .88f, 0}, mat4::rotX(th)); b[T + 1] = b[T] * about({side * lx, .49f, 0}, mat4::rotX(kn)); b[T + 2] = b[T + 1] * about({side * lx, .09f, 0}, mat4::rotX(-(th + kn) * .55f));
    };
    leg(TL, 1, -s, -std::cos(a)); leg(TR, -1, s, std::cos(a));
    float base = float(out.bones.size());
    for (auto& k : b) for (int r = 0; r < 3; r++) out.bones.push_back({k.m[r], k.m[4 + r], k.m[8 + r], k.m[12 + r]});
    for (uint32_t c : {l.shirt, l.trousers, l.skin, l.hair}) { vec3 v = linear(c); out.bones.push_back({v.x, v.y, v.z, 1}); }
    mat4 world = mat4::translate(pos) * mat4::rotY(yaw) * mat4::scale({l.height, l.height, l.height});
    auto put = [&](int mesh, uint32_t tint) { Inst i = makeInst(world, tint); i.bone = base; out.opaque.push_back({mesh, i}); };
    put(body[l.wide], 0xFFFFFF); put(head, 0xFFFFFF); put(hair[l.hairMesh], l.accent);
    if (l.beard) put(beard, 0xFFFFFF);
    if (l.glasses) put(glasses, 0xFFFFFF);
    if (l.skirt && !p.sit) put(skirt, 0xFFFFFF);
    if (l.scarf) put(scarf, l.accent);
    if (l.apron) put(apron, l.accent);
    return world * b[FRA] * mat4::translate({-sx - .034f, .83f, .02f});
}
