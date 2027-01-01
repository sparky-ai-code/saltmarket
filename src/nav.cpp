#include <functional>

#include "world.h"

void NavGrid::block(const AABB& b, float inflate) {
    regions.clear();
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++) {
            float x = X0 + (i + .5f) * S, z = Z0 + (j + .5f) * S;
            if (x > b.lo.x - inflate && x < b.hi.x + inflate && z > b.lo.z - inflate && z < b.hi.z + inflate) blocked[size_t(j * W + i)] = 1;
        }
}

int NavGrid::nearestFree(float x, float z, int reach) const {
    int ci = int(std::floor((x - X0) / S)), cj = int(std::floor((z - Z0) / S)), best = -1;
    float bd = 1e9f;
    for (int j = cj - reach; j <= cj + reach; j++)
        for (int i = ci - reach; i <= ci + reach; i++) {
            if (i < 0 || j < 0 || i >= W || j >= H || blocked[size_t(j * W + i)]) continue;
            float d = std::hypot(X0 + (i + .5f) * S - x, Z0 + (j + .5f) * S - z);
            if (d < bd) { bd = d; best = j * W + i; }
        }
    return best;
}

bool NavGrid::sight(vec2 a, vec2 b) const {
    int n = int(length(b - a) / (S * .4f)) + 1;
    for (int i = 0; i <= n; i++) { vec2 p = a + (b - a) * (float(i) / n); if (!free(p.x, p.y)) return false; }
    return true;
}

// Steps along the sides are enough: path() cuts a corner only where both cells beside it are free.
void NavGrid::findRegions() const {
    regions.assign(W * H, 0);
    std::vector<int> todo; int16_t n = 0;
    for (int k = 0; k < W * H; k++) {
        if (blocked[size_t(k)] || regions[size_t(k)]) continue;
        regions[size_t(k)] = ++n; todo.push_back(k);
        while (!todo.empty()) {
            int c = todo.back(), i = c % W, j = c / W; todo.pop_back();
            auto step = [&](int a, int b) {
                if (a < 0 || b < 0 || a >= W || b >= H || blocked[size_t(b * W + a)] || regions[size_t(b * W + a)]) return;
                regions[size_t(b * W + a)] = n; todo.push_back(b * W + a);
            };
            step(i - 1, j); step(i + 1, j); step(i, j - 1); step(i, j + 1);
        }
    }
}

bool NavGrid::path(vec3 from, vec3 to, std::vector<vec2>& out) const {
    out.clear();
    int s = nearestFree(from.x, from.z, 4), g = nearestFree(to.x, to.z, 2);
    if (s < 0 || g < 0) return false;
    if (regions.empty()) findRegions();
    if (regions[size_t(s)] != regions[size_t(g)]) return false;
    cost.assign(W * H, 1e9f); prev.assign(W * H, -1); open.clear();
    auto push = [&](float f, int c) { open.push_back({f, c}); std::push_heap(open.begin(), open.end(), std::greater<>()); };
    auto h = [&](int c) { return std::hypot(float(c % W - g % W), float(c / W - g / W)); };
    cost[size_t(s)] = 0; push(h(s), s);
    while (!open.empty()) {
        auto [f, c] = open.front(); std::pop_heap(open.begin(), open.end(), std::greater<>()); open.pop_back();
        if (c == g) break;
        if (f > cost[size_t(c)] + h(c) + 1e-3f) continue;
        int ci = c % W, cj = c / W;
        for (int dj = -1; dj <= 1; dj++)
            for (int di = -1; di <= 1; di++) {
                int i = ci + di, j = cj + dj;
                if ((!di && !dj) || i < 0 || j < 0 || i >= W || j >= H || blocked[size_t(j * W + i)]) continue;
                if (di && dj && (blocked[size_t(cj * W + i)] || blocked[size_t(j * W + ci)])) continue;
                float nc = cost[size_t(c)] + (di && dj ? 1.4142f : 1.f);
                int n = j * W + i;
                if (nc < cost[size_t(n)] - 1e-4f) { cost[size_t(n)] = nc; prev[size_t(n)] = c; push(nc + h(n), n); }
            }
    }
    if (s != g && prev[size_t(g)] < 0) return false;
    std::vector<vec2> cells;
    for (int c = g; c >= 0; c = prev[size_t(c)]) cells.push_back({X0 + (c % W + .5f) * S, Z0 + (c / W + .5f) * S});
    std::reverse(cells.begin(), cells.end());
    if (free(to.x, to.z)) cells.push_back({to.x, to.z});
    for (size_t i = 0; i < cells.size();) {
        size_t j = cells.size() - 1;
        while (j > i + 1 && !sight(cells[i], cells[j])) j--;
        if (j <= i) break;
        out.push_back(cells[j]); i = j;
    }
    if (out.empty()) out.push_back(cells.back());
    return true;
}
