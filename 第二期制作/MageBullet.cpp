#include "MageBullet.h"
#include "EnemyManager.h"
#include "MapLoader.h"
#include <algorithm>
#include <cmath>

namespace {
VECTOR CastOrigin(const AttackData& shot)
{
    return VAdd(shot.position, VGet(0, 80.0f, 0));
}

// First contact along the entire XZ segment, including shots starting inside.
double FirstContact(VECTOR from, VECTOR delta, VECTOR center, float radius)
{
    const double x = static_cast<double>(from.x) - center.x;
    const double z = static_cast<double>(from.z) - center.z;
    const double dx = delta.x, dz = delta.z;
    const double c = x * x + z * z - static_cast<double>(radius) * radius;
    if (c <= 0) return 0;
    const double a = dx * dx + dz * dz;
    const double b = x * dx + z * dz;
    const double discriminant = b * b - a * c;
    if (a <= 0 || b >= 0 || discriminant < 0) return 2;
    return c / (-b + std::sqrt(discriminant));
}
}

MageBullet::MageBullet(const AttackData& shot, int layer, EnemyManager& targets)
    : Bullet(CastOrigin(shot), VAdd(CastOrigin(shot), VScale(shot.forward, shot.range)),
             layer, shot.moveSpeed > 0 ? shot.range / shot.moveSpeed : 0),
      attack(shot), enemies(targets)
{
}

bool MageBullet::OnTravel(VECTOR from, VECTOR to)
{
    const VECTOR delta = VSub(to, from);
    Enemy* first = nullptr;
    double end = 1.0;
    for (int i = 0; i < enemies.GetEnemyCount(); ++i) {
        Enemy* enemy = enemies.GetEnemy(i);
        if (!enemy->IsActive() || !enemy->IsAlive()) continue;
        const VECTOR center = enemy->GetPosition();
        if (static_cast<int>(center.y / BLOCK_SIZE) != layer) continue;
        const double t = FirstContact(from, delta, center, attack.radius + enemy->GetRadius());
        if (t <= end) {
            end = t;
            first = enemy;
        }
    }

    // Check walls only up to the first enemy, including the final travel frame.
    const VECTOR travel = VScale(delta, static_cast<float>(end));
    const float spacing = (std::max)(1.0f, attack.radius * 0.5f);
    const int steps = (std::max)(1, static_cast<int>(std::ceil(VSize(delta) * end / spacing)));
    for (int i = 0; i <= steps; ++i) {
        const VECTOR point = VAdd(from, VScale(travel, static_cast<float>(i) / steps));
        if (ProjectileBlocked(point, attack.radius, layer)) {
            position = point;
            return true;
        }
    }
    if (!first) return false;
    position = VAdd(from, travel);
    if (attack.blastRadius <= 0.0f) {
        attack.position = position;
        first->ApplyHit(attack);
    }
    return true;
}

void MageBullet::Draw() const
{
    const float r = attack.radius;
    const auto core = attack.blastRadius > 0 ? GetColor(255, 215, 85) : GetColor(90, 235, 255);
    const auto trail = attack.blastRadius > 0 ? GetColor(255, 95, 35) : GetColor(115, 95, 255);
    const int lighting = GetLightEnable();
    SetLightEnable(FALSE);
    for (int i = 1; i <= 4; ++i) {
        const VECTOR tail = VSub(position, VScale(attack.forward, i * r * 0.85f));
        DrawSphere3D(tail, r * (0.8f - 0.15f * i), 8, trail, core, TRUE);
    }
    DrawSphere3D(position, r, 12, core, WHITE, TRUE);
    DrawSphere3D(position, r * 1.15f, 8, trail, core, FALSE);
    SetLightEnable(lighting);
}
