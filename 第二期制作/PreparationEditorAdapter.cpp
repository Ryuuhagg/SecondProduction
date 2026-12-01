#include "PreparationEditorAdapter.h"
#include "PlayerEditor.h"

class PreparationEditorAdapter::Impl
{
public:
	PlayerEditor editor;
	bool initialized = false;
};

PreparationEditorAdapter::PreparationEditorAdapter() : impl(std::make_unique<Impl>()) {}
PreparationEditorAdapter::~PreparationEditorAdapter() = default;

bool PreparationEditorAdapter::Initialize(const std::filesystem::path& projectRoot,
	                                          std::string& error)
{
	const auto catalog = projectRoot / "data" / "editor_placeables.csv";
	impl->initialized = impl->editor.Initialize(catalog.string(), "arena", error, false);
	return impl->initialized;
}

void PreparationEditorAdapter::Update(float seconds)
{
	if (!impl->initialized)
		return;
	impl->editor.Update(seconds, false);
}

void PreparationEditorAdapter::Draw()
{
	if (impl->initialized)
		impl->editor.Draw();
}

bool PreparationEditorAdapter::ExitRequested() const
{
	return impl->initialized && impl->editor.ExitRequested();
}
