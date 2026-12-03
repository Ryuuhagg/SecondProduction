#pragma once

#include "Bullet.h"
#include <cstddef>
#include <functional>
#include <memory>
#include <vector>

// 弾の移動と寿命を管理する。着弾時の処理は発射元から受け取る。
class BulletManager
{
public:
    // 弾が目的地に到達したときに一度だけ呼び出す。
    using ImpactHandler = std::function<void(const Bullet&)>;

    void Spawn(std::unique_ptr<Bullet> bullet, ImpactHandler onImpact = {});
    void Update(float seconds);
    void Draw(int visibleLayer) const;
    void Clear();
    std::size_t Size() const { return bullets.size(); }

private:
    struct Entry
    {
        std::unique_ptr<Bullet> bullet;
        ImpactHandler onImpact;
    };

    std::vector<Entry> bullets;
};
