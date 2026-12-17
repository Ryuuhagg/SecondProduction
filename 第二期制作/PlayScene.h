#pragma once
#include "Scene.h"
#include "PlayerEditor.h"
#include <filesystem>

// 元のScene/SceneManagerへ準備画面を接続する。
// シーンを変えず、PlayerEditor内の準備／戦闘で設置とPlayer操作を切り替える。
class PlayScene : public Scene
{
public:
    explicit PlayScene(SceneManager& manager);

    PlayScene(
        SceneManager& manager,
        std::shared_ptr<PlayerEditor> resumedEditor
    );
    bool Initialize(const std::filesystem::path& dataRoot, std::string& error);
    void Init() override;
    void UISet() override;
    void Update() override;
    void Draw() override;
    bool CaptureSmokeTest(const std::string& path);
private:
    std::shared_ptr<PlayerEditor> editor;
    int previousTime = 0;
};
