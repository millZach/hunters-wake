#include "geometry.hpp"
#include <numbers>
#include <vector>

namespace undertow {
namespace {
using namespace sim;

float yawTo(Vec3 a, Vec3 b) { return std::atan2(b.x-a.x,a.z-b.z); }

float turn(float yaw, float target) {
    float diff = std::remainder(target-yaw,2*std::numbers::pi_v<float>);
    return yaw + std::clamp(diff,-3.7f*dt,3.7f*dt);
}

// Two layers preserve both routes where the bridge crosses the underpass.
// Build only for obstructed paths, using the current shelters as obstacles.
Vec3 route(const World& w, const Match& m, int seat, Vec3 goal) {
    auto start = m.players[seat].feet;
    if (std::abs(start.y-goal.y) < .2f) {
        const int samples = static_cast<int>(flatDistance(start,goal)/.25f)+1;
        bool clear = true;
        for (int j = 1; j <= samples; ++j) {
            const float t = static_cast<float>(j)/samples;
            Vec3 v{std::lerp(start.x,goal.x,t),start.y,std::lerp(start.z,goal.z,t)};
            if (!fits(w,m,v,standing)) { clear = false; break; }
            if (start.y > 1.f) {
                bool supported = false;
                for (const auto& b : w.solids)
                    if (overlaps(b,v,0,0) && std::abs(top(b,v)-v.y)<.2f) supported = true;
                if (!supported) { clear = false; break; }
            }
        }
        if (clear) return goal;
    }

    auto base = bounds(w);
    constexpr float spacing = .75f;
    const int nx = static_cast<int>((base.hi.x-base.lo.x)/spacing);
    const int nz = static_cast<int>((base.hi.z-base.lo.z)/spacing);
    if (nx <= 0 || nz <= 0 || nx > 256 || nz > 256) return goal;
    struct Node { Vec3 feet{}; int prev{-1}; bool open{}; };
    std::vector<Node> grid(2*nx*nz);
    int root = -1;
    float best = 1e6f;
    auto distance = [](Vec3 a, Vec3 b) {
        const float x = a.x-b.x, z = a.z-b.z, y = a.y-b.y;
        return x*x+z*z+4*y*y;
    };
    for (int z = 0; z < nz; ++z) for (int x = 0; x < nx; ++x) {
        Vec3 v{base.lo.x+(x+.5f)*spacing,base.hi.y,base.lo.z+(z+.5f)*spacing};
        if (m.phase == Phase::Prepare && !homeSide(w,seat,v.z,radius)) continue;
        float upper = v.y;
        for (const auto& b : w.solids)
            if (overlaps(b,v,0,0)) upper = std::max(upper,top(b,v));
        for (int layer = 0; layer < 2; ++layer) {
            if (layer && upper <= v.y+eps) continue;
            if (layer) v.y = upper;
            if (!fits(w,m,v,standing)) continue;
            const int id = 2*(z*nx+x)+layer;
            grid[id] = {v,-1,true};
            float cost = distance(v,start);
            if (cost < best) { best = cost; root = id; }
        }
    }
    if (root < 0) return goal;
    std::vector<int> queue{root};
    grid[root].prev = root;
    int end = root;
    best = distance(grid[root].feet,goal);
    for (std::size_t head = 0; head < queue.size(); ++head) {
        int id = queue[head], cell = id/2;
        for (int stride : {-1,1,-nx,nx}) {
            if ((stride == -1 && cell%nx == 0) || (stride == 1 && cell%nx == nx-1)) continue;
            int next = 2*(cell+stride);
            if (next < 0 || next >= static_cast<int>(grid.size())) continue;
            for (int k : {next,next+1}) {
                auto& node = grid[k];
                if (!node.open || node.prev != -1 ||
                    std::abs(node.feet.y-grid[id].feet.y) > .44f) continue;
                node.prev = id;
                queue.push_back(k);
                const float cost = distance(node.feet,goal);
                if (cost < best) { best = cost; end = k; }
            }
        }
    }
    if (end == root) return goal;
    while (grid[end].prev != root) end = grid[end].prev;
    return grid[end].feet;
}

void steer(const World& w, const Match& m, int seat, Input& cmd, Vec3 target) {
    const auto& p = m.players[seat];
    if (flatDistance(p.feet,target) < .36f && std::abs(p.feet.y-target.y) < .5f) return;
    const float dir = yawTo(p.feet,route(w,m,seat,target));
    cmd.yaw = turn(p.yaw,dir);
    cmd.forward = std::cos(dir-cmd.yaw);
    cmd.strafe = std::sin(dir-cmd.yaw);
    if (flatDistance(p.feet,target) > 2.f) cmd.buttons |= Sprint;
}

} // namespace

Input practiceInput(const World& w, const Match& m, int seat) {
    if (seat < 0 || seat > 1) return {};
    const auto& p = m.players[seat];
    Input cmd{p.ack+1,0,0,p.yaw,0,0};
    if (m.phase == Phase::Result) { cmd.buttons = Ready; return cmd; }
    if (m.phase == Phase::Waiting || !p.active) return cmd;
    if (m.phase == Phase::Prepare) {
        if (!p.carrying && !p.deployed) {
            float best = 1e6f;
            Vec3 target{};
            for (int i = 0; i < 3; ++i) {
                if (m.pickupOwner[i] != -1 || !homeSide(w,seat,w.pickups[i].z,0)) continue;
                const float d = flatDistance(p.feet,w.pickups[i]);
                if (d < best) { best = d; target = w.pickups[i]; }
            }
            if (best < 1e6f) {
                if (best < reach-.12f) cmd.buttons |= Interact;
                else steer(w,m,seat,cmd,target);
                return cmd;
            }
        }
        const bool northSide = north(w,seat);
        if (p.carrying) {
            // Build beside the entrance and leave a lane to run around the end.
            Vec3 build{northSide ? 8.65f : 6.3f,0,w.divideZ+(northSide ? -10.f : 10.f)};
            if (flatDistance(p.feet,build) > .55f) steer(w,m,seat,cmd,build);
            else {
                cmd.yaw = turn(p.yaw,northSide ? std::numbers::pi_v<float> : 0.f);
                if (std::abs(std::sin(cmd.yaw)) < .08f) cmd.buttons |= Shelter;
            }
        } else {
            Vec3 staging{northSide ? 6.15f : 8.85f,0,w.divideZ+(northSide ? -5.1f : 5.1f)};
            steer(w,m,seat,cmd,staging);
            if (flatDistance(p.feet,staging) < .4f)
                cmd.yaw = turn(p.yaw,northSide ? std::numbers::pi_v<float> : 0.f);
        }
        return cmd;
    }

    if (huntTicks-m.remaining < 36) return cmd;
    const auto& target = m.players[1-seat];
    Vec3 aim = above(target.feet,height(target)*.68f);
    if (p.role == Role::Cyborg && lineOfSight(w,m,eyes(p),aim)) {
        cmd.yaw = turn(p.yaw,yawTo(p.feet,aim));
        float pitch = std::atan2(aim.y-eyes(p).y,flatDistance(p.feet,aim));
        cmd.pitch = p.pitch+std::clamp(pitch-p.pitch,-2.f*dt,2.f*dt);
        cmd.buttons |= Focus;
    } else {
        steer(w,m,seat,cmd,target.feet);
    }
    return cmd;
}
} // namespace undertow
