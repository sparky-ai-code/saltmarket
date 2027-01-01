#include <functional>
#include <queue>

#include "world.h"

void NavGrid::block(const AABB& b, float inflate) {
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

bool NavGrid::path(vec3 from, vec3 to, std::vector<vec2>& out) const {
    out.clear();
    int s = nearestFree(from.x, from.z, 4), g = nearestFree(to.x, to.z, 2);
    if (s < 0 || g < 0) return false;
    std::vector<float> cost(W * H, 1e9f);
    std::vector<int> prev(W * H, -1);
    using Node = std::pair<float, int>;
    std::priority_queue<Node, std::vector<Node>, std::greater<>> q;
    auto h = [&](int c) { return std::hypot(float(c % W - g % W), float(c / W - g / W)); };
    cost[size_t(s)] = 0; q.push({h(s), s});
    while (!q.empty()) {
        auto [f, c] = q.top(); q.pop();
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
                if (nc < cost[size_t(n)] - 1e-4f) { cost[size_t(n)] = nc; prev[size_t(n)] = c; q.push({nc + h(n), n}); }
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
