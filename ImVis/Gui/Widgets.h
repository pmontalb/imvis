#pragma once

#include "ImVis/Core/Colormaps.h"
#include "ImVis/Core/Types.h"
#include "ImVis/Gui/Scopes.h"

#include <array>
#include <concepts>
#include <cstddef>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>

namespace ImVis
{
	struct SliderOptions
	{
		bool logarithmic = false;
		bool alwaysClamp = false;
		std::string_view format {};

		[[nodiscard]] constexpr int ToImGuiFlags() const noexcept
		{
			int flags = 0;
			if (logarithmic) { flags |= ImGuiSliderFlags_Logarithmic; }
			if (alwaysClamp) { flags |= ImGuiSliderFlags_AlwaysClamp; }
			return flags;
		}
	};

	struct InputTextOptions
	{
		bool readOnly = false;
		bool enterReturnsTrue = false;
		bool password = false;
		bool autoSelectAll = false;
		std::string_view hint {};

		[[nodiscard]] constexpr int ToImGuiFlags() const noexcept
		{
			int flags = 0;
			if (readOnly) { flags |= ImGuiInputTextFlags_ReadOnly; }
			if (enterReturnsTrue) { flags |= ImGuiInputTextFlags_EnterReturnsTrue; }
			if (password) { flags |= ImGuiInputTextFlags_Password; }
			if (autoSelectAll) { flags |= ImGuiInputTextFlags_AutoSelectAll; }
			return flags;
		}
	};

	// ---- Text & Layout ----
	void Text(std::string_view text) noexcept;
	void TextColored(Color4 color, std::string_view text) noexcept;
	void TextDisabled(std::string_view text) noexcept;
	void TextWrapped(std::string_view text) noexcept;
	void BulletText(std::string_view text) noexcept;

	void Separator() noexcept;
	void SeparatorText(std::string_view label);
	void SameLine(float offsetFromStartX = 0.0f, float spacing = -1.0f) noexcept;
	void Spacing() noexcept;
	void NewLine() noexcept;
	void Dummy(Vec2 size) noexcept;

	// ---- Keyboard Shortcuts ----
	[[nodiscard]] bool IsKeyPressed(ImGuiKey key, bool repeat = false) noexcept;
	[[nodiscard]] bool IsShortcutPressed(ImGuiKey key, bool ctrl = true, bool shift = false, bool alt = false) noexcept;

	// ---- Buttons & Toggles ----
	[[nodiscard]] bool Button(std::string_view label, Vec2 size = { 0.0f, 0.0f });
	[[nodiscard]] bool SmallButton(std::string_view label);
	bool Checkbox(std::string_view label, bool& value);
	bool RadioButton(std::string_view label, bool active);
	bool RadioButton(std::string_view label, int& value, int buttonValue);
	bool Selectable(std::string_view label, bool selected = false, Vec2 size = { 0.0f, 0.0f });
	bool MenuItem(std::string_view label, std::string_view shortcut = {}, bool selected = false, bool enabled = true);
	void ProgressBar(float fraction, Vec2 size = { -1.0f, 0.0f }, std::string_view overlay = {});

	// ---- Scalars & Vectors (Zero Raw Pointers) ----
	bool Slider(std::string_view label, float& value, float minVal, float maxVal, const SliderOptions& opts = {});
	bool Slider(std::string_view label, double& value, double minVal, double maxVal, const SliderOptions& opts = {});
	bool Slider(std::string_view label, int& value, int minVal, int maxVal, const SliderOptions& opts = {});
	bool Slider(std::string_view label, Vec2& value, float minVal, float maxVal, const SliderOptions& opts = {});
	bool Slider(std::string_view label, Vec3& value, float minVal, float maxVal, const SliderOptions& opts = {});
	bool Slider(std::string_view label, Vec4& value, float minVal, float maxVal, const SliderOptions& opts = {});

	bool Drag(std::string_view label, float& value, float speed = 0.1f, float minVal = 0.0f, float maxVal = 0.0f, const SliderOptions& opts = {});
	bool Drag(std::string_view label, double& value, float speed = 0.1f, double minVal = 0.0, double maxVal = 0.0, const SliderOptions& opts = {});
	bool Drag(std::string_view label, int& value, float speed = 1.0f, int minVal = 0, int maxVal = 0, const SliderOptions& opts = {});

	bool Input(std::string_view label, float& value, float step = 0.0f, float stepFast = 0.0f);
	bool Input(std::string_view label, double& value, double step = 0.0, double stepFast = 0.0);
	bool Input(std::string_view label, int& value, int step = 1, int stepFast = 100);

	// ---- Auto-Resizing std::string Text Inputs ----
	bool InputText(std::string_view label, std::string& text, const InputTextOptions& opts = {});
	bool InputTextMultiline(std::string_view label, std::string& text, Vec2 size = { 0.0f, 0.0f }, const InputTextOptions& opts = {});

	// ---- Colors & Colormaps ----
	bool ColorEdit(std::string_view label, Color4& color, bool alpha = true);
	bool ColorPicker(std::string_view label, Color4& color, bool alpha = true);
	[[nodiscard]] bool ColorButton(std::string_view descId, Color4 color, Vec2 size = { 0.0f, 0.0f });
	bool ColormapPicker(std::string_view label, Colormap& colormap);

	// ---- Popups & Item Queries ----
	void OpenPopup(std::string_view id);
	void CloseCurrentPopup() noexcept;
	void SetItemTooltip(std::string_view text);
	[[nodiscard]] bool IsItemHovered() noexcept;
	[[nodiscard]] bool IsItemClicked(int mouseButton = 0) noexcept;
	[[nodiscard]] bool IsItemActive() noexcept;
	[[nodiscard]] bool IsItemEdited() noexcept;
	[[nodiscard]] bool IsItemDeactivatedAfterEdit() noexcept;
	[[nodiscard]] Vec2 GetContentRegionAvail() noexcept;

	// ---- Declarative Docking Layout ----
	// Builds a DockSpace over the main viewport and docks leftWindow on the left
	// (occupying leftRatio of width) and centerWindow in the remaining space on first frame.
	void DockSpaceLeftCenter(std::string_view leftWindow, std::string_view centerWindow, float leftRatio = 0.18f);

	// ---- Generic Range Combo (std::array, std::vector, std::span of string-like items) ----
	template<std::ranges::random_access_range RangeT>
		requires std::convertible_to<std::ranges::range_reference_t<RangeT>, std::string_view>
	bool Combo(const std::string_view label, std::size_t& currentIndex, const RangeT& items)
	{
		const std::size_t count = std::ranges::size(items);
		if (count == 0)
		{
			return false;
		}
		if (currentIndex >= count)
		{
			currentIndex = 0;
		}

		bool changed = false;
		const std::string_view preview(items[currentIndex]);
		if (const auto combo = ComboScope(label, preview))
		{
			for (std::size_t i = 0; i < count; ++i)
			{
				const bool isSelected = (i == currentIndex);
				if (Selectable(std::string_view(items[i]), isSelected))
				{
					currentIndex = i;
					changed = true;
				}
				if (isSelected)
				{
					ImGui::SetItemDefaultFocus();
				}
			}
		}
		return changed;
	}

	// ---- Generic Range ListBox (zero raw pointers) ----
	template<std::ranges::random_access_range RangeT>
		requires std::convertible_to<std::ranges::range_reference_t<RangeT>, std::string_view>
	bool ListBox(const std::string_view label, std::size_t& currentIndex, const RangeT& items, const Vec2 size = { 0.0f, 0.0f })
	{
		const std::size_t count = std::ranges::size(items);
		if (count == 0)
		{
			return false;
		}
		if (currentIndex >= count)
		{
			currentIndex = 0;
		}

		bool changed = false;
		if (const auto lb = ListBoxScope(label, size))
		{
			for (std::size_t i = 0; i < count; ++i)
			{
				const bool isSelected = (i == currentIndex);
				if (Selectable(std::string_view(items[i]), isSelected))
				{
					currentIndex = i;
					changed = true;
				}
				if (isSelected)
				{
					ImGui::SetItemDefaultFocus();
				}
			}
		}
		return changed;
	}
}	 // namespace ImVis
