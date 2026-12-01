#pragma once

#include <filesystem>
#include <memory>
#include <string>

class PreparationEditorAdapter
{
public:
	PreparationEditorAdapter();
	~PreparationEditorAdapter();
	bool Initialize(const std::filesystem::path& projectRoot, std::string& error);
	void Update(float seconds);
	void Draw();
	bool ExitRequested() const;

private:
	class Impl;
	std::unique_ptr<Impl> impl;
};
