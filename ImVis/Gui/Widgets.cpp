#include "ImVis/Gui/Widgets.h"
#include "IgnoreWarning.h"

__START_IGNORING_WARNINGS__
#if defined(__clang__)
	__IGNORE_WARNING__("-Weverything")
#elif defined(_MSC_VER)
	__IGNORE_WARNING__(4100)
	__IGNORE_WARNING__(4244)
	__IGNORE_WARNING__(4267)
	__IGNORE_WARNING__(4464)
#else
	__IGNORE_WARNING__("-Wconversion")
	__IGNORE_WARNING__("-Wsign-conversion")
	__IGNORE_WARNING__("-Wold-style-cast")
	__IGNORE_WARNING__("-Wshadow")
	__IGNORE_WARNING__("-Wzero-as-null-pointer-constant")
	__IGNORE_WARNING__("-Weffc++")
#endif
#include <imgui_internal.h>
__STOP_IGNORING_WARNINGS__

#include <array>

namespace ImVis
{
	namespace
	{
		int StringResizeCallback(ImGuiInputTextCallbackData* data) noexcept
		{
			if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
			{
				auto* str = static_cast<std::string*>(data->UserData);
				str->resize(static_cast<std::size_t>(data->BufTextLen));
				data->Buf = str->data();
			}
			return 0;
		}
	}	 // namespace

	void Text(const std::string_view text) noexcept
	{
		ImGui::TextUnformatted(text.data(), text.data() + text.size());
	}

	void TextColored(const Color4 color, const std::string_view text) noexcept
	{
		const StyleColorScope scope(ColorSlot::Text, color);
		ImGui::TextUnformatted(text.data(), text.data() + text.size());
	}

	void TextDisabled(const std::string_view text) noexcept
	{
		const StyleColorScope scope(ColorSlot::Text, Color4 {
			ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled).x,
			ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled).y,
			ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled).z,
			ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled).w
		});
		ImGui::TextUnformatted(text.data(), text.data() + text.size());
	}

	void TextWrapped(const std::string_view text) noexcept
	{
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextUnformatted(text.data(), text.data() + text.size());
		ImGui::PopTextWrapPos();
	}

	void BulletText(const std::string_view text) noexcept
	{
		ImGui::Bullet();
		ImGui::SameLine();
		ImGui::TextUnformatted(text.data(), text.data() + text.size());
	}

	void Separator() noexcept { ImGui::Separator(); }

	void SeparatorText(const std::string_view label)
	{
		ImGui::SeparatorText(detail::NullTermView(label).CStr());
	}

	void SameLine(const float offsetFromStartX, const float spacing) noexcept
	{
		ImGui::SameLine(offsetFromStartX, spacing);
	}

	void Spacing() noexcept { ImGui::Spacing(); }
	void NewLine() noexcept { ImGui::NewLine(); }
	void Dummy(const Vec2 size) noexcept { ImGui::Dummy(ImVec2(size.x, size.y)); }

	bool Button(const std::string_view label, const Vec2 size)
	{
		return ImGui::Button(detail::NullTermView(label).CStr(), ImVec2(size.x, size.y));
	}

	bool SmallButton(const std::string_view label)
	{
		return ImGui::SmallButton(detail::NullTermView(label).CStr());
	}

	bool Checkbox(const std::string_view label, bool& value)
	{
		return ImGui::Checkbox(detail::NullTermView(label).CStr(), &value);
	}

	bool RadioButton(const std::string_view label, const bool active)
	{
		return ImGui::RadioButton(detail::NullTermView(label).CStr(), active);
	}

	bool RadioButton(const std::string_view label, int& value, const int buttonValue)
	{
		return ImGui::RadioButton(detail::NullTermView(label).CStr(), &value, buttonValue);
	}

	bool Selectable(const std::string_view label, const bool selected, const Vec2 size)
	{
		return ImGui::Selectable(detail::NullTermView(label).CStr(), selected, 0, ImVec2(size.x, size.y));
	}

	bool MenuItem(const std::string_view label, const std::string_view shortcut, const bool selected, const bool enabled)
	{
		const detail::NullTermView lbl(label);
		const detail::NullTermView sc(shortcut);
		return ImGui::MenuItem(lbl.CStr(), shortcut.empty() ? nullptr : sc.CStr(), selected, enabled);
	}

	void ProgressBar(const float fraction, const Vec2 size, const std::string_view overlay)
	{
		const detail::NullTermView ov(overlay);
		ImGui::ProgressBar(fraction, ImVec2(size.x, size.y), overlay.empty() ? nullptr : ov.CStr());
	}

	bool Slider(const std::string_view label, float& value, const float minVal, const float maxVal, const SliderOptions& opts)
	{
		const detail::NullTermView lbl(label);
		const detail::NullTermView fmt(opts.format.empty() ? "%.3f" : opts.format);
		return ImGui::SliderFloat(lbl.CStr(), &value, minVal, maxVal, fmt.CStr(), opts.ToImGuiFlags());
	}

	bool Slider(const std::string_view label, double& value, const double minVal, const double maxVal, const SliderOptions& opts)
	{
		const detail::NullTermView lbl(label);
		const detail::NullTermView fmt(opts.format.empty() ? "%.4g" : opts.format);
		return ImGui::SliderScalar(lbl.CStr(), ImGuiDataType_Double, &value, &minVal, &maxVal, fmt.CStr(), opts.ToImGuiFlags());
	}

	bool Slider(const std::string_view label, int& value, const int minVal, const int maxVal, const SliderOptions& opts)
	{
		const detail::NullTermView lbl(label);
		const detail::NullTermView fmt(opts.format.empty() ? "%d" : opts.format);
		return ImGui::SliderInt(lbl.CStr(), &value, minVal, maxVal, fmt.CStr(), opts.ToImGuiFlags());
	}

	bool Slider(const std::string_view label, Vec2& value, const float minVal, const float maxVal, const SliderOptions& opts)
	{
		std::array<float, 2> tmp { value.x, value.y };
		const detail::NullTermView lbl(label);
		const detail::NullTermView fmt(opts.format.empty() ? "%.3f" : opts.format);
		const bool changed = ImGui::SliderFloat2(lbl.CStr(), tmp.data(), minVal, maxVal, fmt.CStr(), opts.ToImGuiFlags());
		if (changed)
		{
			value = { tmp[0], tmp[1] };
		}
		return changed;
	}

	bool Slider(const std::string_view label, Vec3& value, const float minVal, const float maxVal, const SliderOptions& opts)
	{
		std::array<float, 3> tmp { value.x, value.y, value.z };
		const detail::NullTermView lbl(label);
		const detail::NullTermView fmt(opts.format.empty() ? "%.3f" : opts.format);
		const bool changed = ImGui::SliderFloat3(lbl.CStr(), tmp.data(), minVal, maxVal, fmt.CStr(), opts.ToImGuiFlags());
		if (changed)
		{
			value = { tmp[0], tmp[1], tmp[2] };
		}
		return changed;
	}

	bool Slider(const std::string_view label, Vec4& value, const float minVal, const float maxVal, const SliderOptions& opts)
	{
		std::array<float, 4> tmp { value.x, value.y, value.z, value.w };
		const detail::NullTermView lbl(label);
		const detail::NullTermView fmt(opts.format.empty() ? "%.3f" : opts.format);
		const bool changed = ImGui::SliderFloat4(lbl.CStr(), tmp.data(), minVal, maxVal, fmt.CStr(), opts.ToImGuiFlags());
		if (changed)
		{
			value = { tmp[0], tmp[1], tmp[2], tmp[3] };
		}
		return changed;
	}

	bool Drag(const std::string_view label, float& value, const float speed, const float minVal, const float maxVal, const SliderOptions& opts)
	{
		const detail::NullTermView lbl(label);
		const detail::NullTermView fmt(opts.format.empty() ? "%.3f" : opts.format);
		return ImGui::DragFloat(lbl.CStr(), &value, speed, minVal, maxVal, fmt.CStr(), opts.ToImGuiFlags());
	}

	bool Drag(const std::string_view label, double& value, const float speed, const double minVal, const double maxVal, const SliderOptions& opts)
	{
		const detail::NullTermView lbl(label);
		const detail::NullTermView fmt(opts.format.empty() ? "%.4g" : opts.format);
		return ImGui::DragScalar(lbl.CStr(), ImGuiDataType_Double, &value, speed, &minVal, &maxVal, fmt.CStr(), opts.ToImGuiFlags());
	}

	bool Drag(const std::string_view label, int& value, const float speed, const int minVal, const int maxVal, const SliderOptions& opts)
	{
		const detail::NullTermView lbl(label);
		const detail::NullTermView fmt(opts.format.empty() ? "%d" : opts.format);
		return ImGui::DragInt(lbl.CStr(), &value, speed, minVal, maxVal, fmt.CStr(), opts.ToImGuiFlags());
	}

	bool Input(const std::string_view label, float& value, const float step, const float stepFast)
	{
		return ImGui::InputFloat(detail::NullTermView(label).CStr(), &value, step, stepFast);
	}

	bool Input(const std::string_view label, double& value, const double step, const double stepFast)
	{
		return ImGui::InputDouble(detail::NullTermView(label).CStr(), &value, step, stepFast);
	}

	bool Input(const std::string_view label, int& value, const int step, const int stepFast)
	{
		return ImGui::InputInt(detail::NullTermView(label).CStr(), &value, step, stepFast);
	}

	bool InputText(const std::string_view label, std::string& text, const InputTextOptions& opts)
	{
		const int flags = opts.ToImGuiFlags() | ImGuiInputTextFlags_CallbackResize;
		const detail::NullTermView lbl(label);
		if (!opts.hint.empty())
		{
			const detail::NullTermView hint(opts.hint);
			return ImGui::InputTextWithHint(lbl.CStr(), hint.CStr(), text.data(), text.capacity() + 1, flags, &StringResizeCallback, &text);
		}
		return ImGui::InputText(lbl.CStr(), text.data(), text.capacity() + 1, flags, &StringResizeCallback, &text);
	}

	bool InputTextMultiline(const std::string_view label, std::string& text, const Vec2 size, const InputTextOptions& opts)
	{
		const int flags = opts.ToImGuiFlags() | ImGuiInputTextFlags_CallbackResize;
		const detail::NullTermView lbl(label);
		return ImGui::InputTextMultiline(lbl.CStr(), text.data(), text.capacity() + 1, ImVec2(size.x, size.y), flags, &StringResizeCallback, &text);
	}

	bool ColorEdit(const std::string_view label, Color4& color, const bool alpha)
	{
		std::array<float, 4> tmp { color.r, color.g, color.b, color.a };
		const detail::NullTermView lbl(label);
		const bool changed = alpha ? ImGui::ColorEdit4(lbl.CStr(), tmp.data()) : ImGui::ColorEdit3(lbl.CStr(), tmp.data());
		if (changed)
		{
			color = { tmp[0], tmp[1], tmp[2], alpha ? tmp[3] : color.a };
		}
		return changed;
	}

	bool ColorPicker(const std::string_view label, Color4& color, const bool alpha)
	{
		std::array<float, 4> tmp { color.r, color.g, color.b, color.a };
		const detail::NullTermView lbl(label);
		const bool changed = alpha ? ImGui::ColorPicker4(lbl.CStr(), tmp.data()) : ImGui::ColorPicker3(lbl.CStr(), tmp.data());
		if (changed)
		{
			color = { tmp[0], tmp[1], tmp[2], alpha ? tmp[3] : color.a };
		}
		return changed;
	}

	bool ColorButton(const std::string_view descId, const Color4 color, const Vec2 size)
	{
		return ImGui::ColorButton(detail::NullTermView(descId).CStr(), ImVec4(color.r, color.g, color.b, color.a), 0, ImVec2(size.x, size.y));
	}

	bool ColormapPicker(const std::string_view label, Colormap& colormap)
	{
		static constexpr std::array<std::string_view, 12> kNames {
			"Parula (MATLAB)", "Viridis", "Plasma", "Inferno", "Magma", "Turbo", "Jet", "CoolWarm", "RdBu", "Gray", "Hot", "HSV"
		};
		auto idx = static_cast<std::size_t>(colormap);
		if (Combo(label, idx, kNames))
		{
			colormap = static_cast<Colormap>(idx);
			return true;
		}
		return false;
	}

	void OpenPopup(const std::string_view id)
	{
		ImGui::OpenPopup(detail::NullTermView(id).CStr());
	}

	void CloseCurrentPopup() noexcept { ImGui::CloseCurrentPopup(); }

	void SetItemTooltip(const std::string_view text)
	{
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		{
			Tooltip([&]() { Text(text); });
		}
	}

	bool IsItemHovered() noexcept { return ImGui::IsItemHovered(); }
	bool IsItemClicked(const int mouseButton) noexcept { return ImGui::IsItemClicked(mouseButton); }
	bool IsItemActive() noexcept { return ImGui::IsItemActive(); }
	bool IsItemEdited() noexcept { return ImGui::IsItemEdited(); }
	bool IsItemDeactivatedAfterEdit() noexcept { return ImGui::IsItemDeactivatedAfterEdit(); }

	Vec2 GetContentRegionAvail() noexcept
	{
		const ImVec2 avail = ImGui::GetContentRegionAvail();
		return { avail.x, avail.y };
	}

	bool IsKeyPressed(const ImGuiKey key, const bool repeat) noexcept
	{
		return !ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(key, repeat);
	}

	bool IsShortcutPressed(const ImGuiKey key, const bool ctrl, const bool shift, const bool alt) noexcept
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (io.WantTextInput)
		{
			return false;
		}
		return io.KeyCtrl == ctrl && io.KeyShift == shift && io.KeyAlt == alt && ImGui::IsKeyPressed(key, false);
	}

	void DockSpaceLeftCenter(const std::string_view leftWindow, const std::string_view centerWindow, const float leftRatio)
	{
		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		const ImGuiID dockspaceId = ImGui::DockSpaceOverViewport(0, viewport, ImGuiDockNodeFlags_None);

		if (ImGui::DockBuilderGetNode(dockspaceId) == nullptr || !ImGui::DockBuilderGetNode(dockspaceId)->IsSplitNode())
		{
			ImGui::DockBuilderRemoveNode(dockspaceId);
			ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
			ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->WorkSize);

			ImGuiID leftId = 0;
			ImGuiID centerId = 0;
			ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Left, leftRatio, &leftId, &centerId);

			ImGui::DockBuilderDockWindow(detail::NullTermView(leftWindow).CStr(), leftId);
			ImGui::DockBuilderDockWindow(detail::NullTermView(centerWindow).CStr(), centerId);
			ImGui::DockBuilderFinish(dockspaceId);
		}
	}
}	 // namespace ImVis
