#include "view.h"

void View::begin(const Camera& cam, float aspect, float distance, vec3 room, bool phone) {
    eye = cam.pos; shop = room; strict = phone;
    const bool full = distance >= VIEW_FULL - .5f;
    reach = full ? 1e9f : distance;
    fogEnd = full ? 0 : distance;

    // the four sides of the view and the plane of the eye
    vec3 f = lookDir(cam.yaw, cam.pitch), s = normalize(cross(f, {0, 1, 0})), u = cross(s, f);
    float th = std::tan(cam.fov / 2), tw = th * aspect;
    const vec3 n[5] = {normalize(f * tw + s), normalize(f * tw - s), normalize(f * th + u), normalize(f * th - u), f};
    for (size_t k = 0; k < 5; k++) frustum[k] = {n[k], -dot(n[k], eye)};

    indoors = eye.z > 0 && eye.x > -.5f && eye.x < shop.x + .5f && eye.z < shop.z + .5f;
    atDoor = std::fabs(eye.z) < .35f;  // too close to the front to tell the two sides apart

    // the shop front: a door and windows from wall to wall
    const vec3 lo{-.05f, 0, 0}, hi{shop.x + .05f, 2.7f, 0}, mid = (lo + hi) * .5f, half = (hi - lo) * .5f + vec3{0, 0, .1f};
    front = true;
    for (auto& p : frustum) if (outside(p, mid, half)) front = false;
    const vec3 corner[4] = {{lo.x, lo.y, 0}, {hi.x, lo.y, 0}, {hi.x, hi.y, 0}, {lo.x, hi.y, 0}};
    for (size_t k = 0; k < 4; k++) {
        vec3 q = cross(corner[k] - eye, corner[(k + 1) % 4] - eye);
        if (dot(q, mid - eye) < 0) q = q * -1;
        q = normalize(q);
        opening[k] = {q, -dot(q, eye)};
    }

    // from far down the street the shop's inside is a few pixels: its glass turns solid there
    vec3 nearest{clampv(eye.x, lo.x, hi.x), 0, 0};
    float away = distXZ(nearest, eye), limit = clampv(distance * .4f, 16.f, 40.f);
    paneSolid = strict && !indoors ? smooth(limit * .65f, limit, away) : 0;

    // what the nearest shelf backs hide
    covers.clear();
    if (!strict || !indoors) return;
    for (auto& w : backs) {
        vec3 a{w.a.x, 0, w.a.y}, b{w.b.x, 0, w.b.y}, along = b - a, c = (a + b) * .5f;
        vec3 away3 = normalize({along.z, 0, -along.x});
        float gap = dot(away3, a - eye);
        if (gap < 0) { away3 = away3 * -1; gap = -gap; }
        if (gap < .12f || gap > 9 || covers.size() >= 12) continue;
        auto upright = [&](vec3 edge) {  // the upright plane through the eye and one end, facing the other end
            vec3 d = edge - eye, q = normalize({d.z, 0, -d.x});
            if (dot(q, c - eye) < 0) q = q * -1;
            return Plane{q, -dot(q, eye)};
        };
        vec3 ta = a, tb = b; ta.y = tb.y = w.top;
        vec3 down = normalize(cross(ta - eye, tb - eye));
        if (down.y > 0) down = down * -1;
        covers.push_back({{Plane{away3, -dot(away3, a) - .05f}, upright(a), upright(b), Plane{down, -dot(down, eye)}}});
    }
}

View::Side View::side(vec3 mid, vec3 half) const {
    vec3 lo = mid - half, hi = mid + half;
    if (hi.z < .25f || hi.x < .02f || lo.x > shop.x - .02f || lo.y > shop.y - .05f || lo.z > shop.z) return Side::Out;
    if (lo.z > -.005f && lo.x > -.4f && hi.x < shop.x + .4f && hi.z < shop.z + .4f && hi.y < shop.y + .3f) return Side::In;
    return Side::Both;
}

bool View::wants(vec3 mid, vec3 half) const {
    vec3 d = mid - eye;
    if (std::hypot(d.x, d.z) - std::hypot(half.x, half.z) > reach) return false;
    Side s = side(mid, half);
    bool across = !atDoor && ((s == Side::Out && indoors) || (s == Side::In && !indoors));
    if (!strict) {
        if (!across || front) return true;
        // the shop front is out of view. Things on the street by it can still throw a shadow through the windows.
        return s == Side::Out && mid.z < 0 && std::hypot(d.x, d.z) < 25;
    }
    for (auto& p : frustum) if (outside(p, mid, half)) return false;
    if (across) {
        if (!front || (!indoors && paneSolid >= 1)) return false;
        for (auto& p : opening) if (outside(p, mid, half)) return false;
    }
    for (auto& c : covers) if (within(c.p[0], mid, half) && within(c.p[1], mid, half) && within(c.p[2], mid, half) && within(c.p[3], mid, half)) return false;
    return true;
}
