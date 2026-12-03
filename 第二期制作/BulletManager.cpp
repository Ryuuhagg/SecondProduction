#include "BulletManager.h"
#include <algorithm>
#include <cmath>
#include <utility>

void BulletManager::Spawn(std::unique_ptr<Bullet> bullet, BulletManager::ImpactHandler onImpact)
{
    if (!bullet)
        return;
    bullets.push_back({std::move(bullet), std::move(onImpact)});
}

void BulletManager::Update(float seconds)
{
    if (!std::isfinite(seconds))
        return;

    for (auto& entry : bullets)
    {
        const bool wasActive = entry.bullet->IsActive();
        entry.bullet->Update(seconds);
        if (wasActive && !entry.bullet->IsActive() && entry.onImpact)
            entry.onImpact(*entry.bullet);
    }

    bullets.erase(std::remove_if(bullets.begin(), bullets.end(),
                                 [](const BulletManager::Entry& entry) { return !entry.bullet->IsActive(); }),
                  bullets.end());
}

void BulletManager::Draw(int visibleLayer) const
{
    for (const auto& entry : bullets)
        if (entry.bullet->IsActive() && entry.bullet->Layer() == visibleLayer)
            entry.bullet->Draw();
}

void BulletManager::Clear()
{
    bullets.clear();
}
