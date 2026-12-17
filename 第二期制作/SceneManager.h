//SceneManager.h
#pragma once
#include"Scene.h"
#include"Transition.h"
#include"Option.h"
#include"Sound.h"
#include<memory>
#include <utility>
#include <type_traits>
using namespace std;
class SceneManager {
	unique_ptr<Scene> current;
	unique_ptr<Scene> next;
	unique_ptr<Transition> transition;

	SoundManager soundManager;
public:
	SoundManager& GetSoundManager();

	void Update();
	void Draw();
	void ChangeScene(unique_ptr<Scene> newScene,
					 unique_ptr<Transition> trans = nullptr);
	template<class SceneType, class TransitionType = void, class... Args>
    void ChangeScene(Args&&... args)
    {
        auto newScene = make_unique<SceneType>(
            *this,
            std::forward<Args>(args)...
        );

        if constexpr (std::is_void_v<TransitionType>) {
            ChangeScene(std::move(newScene));
        }
        else {
            ChangeScene(
                std::move(newScene),
                make_unique<TransitionType>()
            );
        }
    }
	void Trans(unique_ptr<Transition> trans);
};