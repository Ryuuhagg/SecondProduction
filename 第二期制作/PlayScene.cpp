#include "PlayScene.h"
#include "SceneManager.h"
#include "Transition.h"
#include "Input.h"
#include "Player.h"
#include <algorithm>
#include <utility>

std::unique_ptr<Scene> CreateWavePlayScene(const std::filesystem::path& dataRoot, std::string& error)
{
    auto scene = std::make_unique<PlayScene>();
    if (!scene->Initialize(dataRoot, error))
        return nullptr;
    return scene;
}

PlayScene::PlayScene(std::shared_ptr<PlayerEditor> resumedEditor) : editor(std::move(resumedEditor))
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

void PlayScene::Update(SceneManager& manager)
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
            sharedEditor->SyncPlacedWallsToGameMap();
            sharedEditor->InitializeBattlePlayer(battlePlayer);
        };
        callbacks->respawnPlayer = [sharedEditor](Player& battlePlayer) { sharedEditor->RespawnBattlePlayer(battlePlayer); };
        callbacks->update = [sharedEditor](float delta, Player& battlePlayer) { sharedEditor->UpdateBattle(delta, battlePlayer); };
        callbacks->drawObjects = [sharedEditor]() { sharedEditor->DrawBattleObjects(); };
        callbacks->finished = [sharedEditor]() { return sharedEditor->BattleFinished(); };
        callbacks->gameOver = [sharedEditor]() { return sharedEditor->BattleGameOver(); };
        callbacks->waveNumber = [sharedEditor]() { return sharedEditor->WaveNumber(); };
        callbacks->enemiesRemaining = [sharedEditor]() { return sharedEditor->RemainingEnemies(); };
        callbacks->totalEnemies = [sharedEditor]() { return sharedEditor->TotalEnemies(); };
        callbacks->baseHP = [sharedEditor]() { return sharedEditor->BaseHP(); };
        callbacks->baseMaxHP = [sharedEditor]() { return sharedEditor->BaseMaxHP(); };
        callbacks->returnToPreparation = [sharedEditor](SceneManager& sceneManager)
        {
            sceneManager.ChangeScene(std::make_unique<PlayScene>(sharedEditor), std::make_unique<Slide>());
        };
        manager.ChangeScene(std::make_unique<Game>(std::move(callbacks)), std::make_unique<Slide>());
        return;
    }
    if (Input::IsKeyTrigger(KEY_INPUT_ESCAPE) && !developerEditorHadControl && !editor->DeveloperEditorActive())
        manager.ChangeScene(std::make_unique<Select>(), std::make_unique<Slide>());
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
