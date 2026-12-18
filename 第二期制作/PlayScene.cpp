#include "PlayScene.h"
#include "SceneManager.h"
#include "Transition.h"
#include "Input.h"
#include "Player.h"
#include <algorithm>
#include <utility>

std::unique_ptr<Scene> CreateWavePlayScene(
    SceneManager& manager,
    const std::filesystem::path& dataRoot,
    std::string& error)
{
    auto scene = std::make_unique<PlayScene>(manager);

    if (!scene->Initialize(dataRoot, error)) {
        return nullptr;
    }

    return scene;
}

PlayScene::PlayScene(SceneManager& manager)
    : Scene(manager)
{
}

PlayScene::PlayScene(
    SceneManager& manager,
    std::shared_ptr<PlayerEditor> resumedEditor)
    : Scene(manager),
    editor(std::move(resumedEditor))
{
    Init();
}

bool PlayScene::Initialize(const std::filesystem::path& dataRoot, std::string& error)
{
    editor = std::make_shared<PlayerEditor>();
    if (!editor->Initialize((dataRoot / "editor_placeables.csv").string(), "arena", error))
        return false;
    editor->SetExternalBattle(true);
    Init();
    return true;
}

void PlayScene::Init()
{
    previousTime = GetNowCount();
    SetMouseDispFlag(TRUE);
    UISet();
}

void PlayScene::UISet()
{
}

void PlayScene::Update()
{
    const int now = GetNowCount();
    const float seconds = (std::max)(0.0f, (std::min)(0.1f, (now - previousTime) / 1000.0f));
    previousTime = now;
    const bool developerEditorHadControl = editor->DeveloperEditorActive();
    editor->Update(seconds, false);
    if (editor->TakeBattleRequest())
    {
        auto sharedEditor = editor;
        auto callbacks = std::make_shared<WaveBattleCallbacks>();
        callbacks->initializePlayer = [sharedEditor](Player& battlePlayer)
        {
            sharedEditor->SyncPlacedObjectsToGameMap();
            sharedEditor->InitializeBattlePlayer(battlePlayer);
        };
        callbacks->respawnPlayer = [sharedEditor](Player& battlePlayer) { sharedEditor->RespawnBattlePlayer(battlePlayer); };
        callbacks->update = [sharedEditor](float delta, Player& battlePlayer) { return sharedEditor->UpdateBattle(delta, battlePlayer); };
        callbacks->drawObjects = [sharedEditor]() { sharedEditor->DrawBattleObjects(); };
        callbacks->enemyPositions = [sharedEditor]() { return sharedEditor->MiniMapEnemyPositions(); };
        callbacks->objectPositions = [sharedEditor]() { return sharedEditor->MiniMapObjectPositions(); };
        callbacks->money = [sharedEditor]() { return sharedEditor->Money(); };
        callbacks->drawEnemyCollision = [sharedEditor]() { sharedEditor->DrawEnemyCollisionDebug(); };
        callbacks->finished = [sharedEditor]() { return sharedEditor->BattleFinished(); };
        callbacks->gameOver = [sharedEditor]() { return sharedEditor->BattleGameOver(); };
        callbacks->cleared = [sharedEditor]() { return sharedEditor->BattleCleared(); };
        callbacks->waveNumber = [sharedEditor]() { return sharedEditor->WaveNumber(); };
        callbacks->enemiesRemaining = [sharedEditor]() { return sharedEditor->RemainingEnemies(); };
        callbacks->totalEnemies = [sharedEditor]() { return sharedEditor->TotalEnemies(); };
        callbacks->remainingEnemyHP = [sharedEditor]() { return sharedEditor->RemainingEnemyHP(); };
        callbacks->totalEnemyHP = [sharedEditor]() { return sharedEditor->TotalEnemyHP(); };
        callbacks->baseHP = [sharedEditor]() { return sharedEditor->BaseHP(); };
        callbacks->baseMaxHP = [sharedEditor]() { return sharedEditor->BaseMaxHP(); };
        callbacks->returnToPreparation = [sharedEditor](SceneManager& sceneManager)
        {
            sceneManager.ChangeScene<PlayScene, Slide>(sharedEditor);
        };
        callbacks->updateLockOn = [sharedEditor](Player& battlePlayer)
        {
            sharedEditor->UpdateBattleLockOn(battlePlayer);
        };
        manager.ChangeScene<Game, Slide>(std::move(callbacks));
        return;
    }
    if (Input::IsKeyTrigger(KEY_INPUT_ESCAPE) && !developerEditorHadControl && !editor->DeveloperEditorActive())
        manager.ChangeScene<Select, Slide>();
}

void PlayScene::Draw()
{
    if (editor)
        editor->Draw();
}

bool PlayScene::CaptureSmokeTest(const std::string& path)
{
    return editor && editor->CaptureSmokeTest(path);
}

