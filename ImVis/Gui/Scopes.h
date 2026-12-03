#pragma once

#include "ImVis/Core/ThirdParty.h"
#include "ImVis/Core/Types.h"

#include <array>
#include <concepts>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace ImVis
{
	namespace detail
	{
		// Stack-allocated null-terminated string helper (zero heap allocation for typical UI labels)
		class NullTermView
		{
		public:
			explicit NullTermView(const std::string_view sv)
			{
				if (sv.size() < _stack.size())
				{
					for (std::size_t i = 0; i < sv.size(); ++i)
					{
						_stack[i] = sv[i];
					}
					_stack[sv.size()] = '\0';
					_ptr = _stack.data();
				}
				else
				{
					_heap.assign(sv.data(), sv.size());
					_ptr = _heap.c_str();
				}
			}

			[[nodiscard]] const char* CStr() const noexcept { return _ptr; }

		private:
			std::array<char, 256> _stack {};
			std::string _heap {};
			const char* _ptr = "";
		};

		enum class ScopeEndPolicy : std::uint8_t
		{
			AlwaysEnd,
			EndIfOpen
		};

		template<auto EndFn, ScopeEndPolicy Policy>
		class [[nodiscard]] BasicScope
		{
		public:
			explicit BasicScope(const bool open) noexcept
				: _open(open)
			{
			}

			~BasicScope() noexcept
			{
				if constexpr (Policy == ScopeEndPolicy::AlwaysEnd)
				{
					EndFn();
				}
				else
				{
					if (_open)
					{
						EndFn();
					}
				}
			}

			BasicScope(const BasicScope&) = delete;
			BasicScope& operator=(const BasicScope&) = delete;
			BasicScope(BasicScope&&) = delete;
			BasicScope& operator=(BasicScope&&) = delete;

			[[nodiscard]] explicit operator bool() const noexcept { return _open; }
			[[nodiscard]] bool IsOpen() const noexcept { return _open; }

		private:
			bool _open = false;
		};
	}	 // namespace detail

	struct WindowOptions
	{
		bool noTitleBar = false;
		bool noResize = false;
		bool noMove = false;
		bool noScrollbar = false;
		bool noCollapse = false;
		bool autoResize = false;
		bool noBackground = false;
		bool menuBar = false;
		bool horizontalScrollbar = false;
		bool noBringToFrontOnFocus = false;
		bool noDocking = false;

		[[nodiscard]] constexpr int ToImGuiFlags() const noexcept
		{
			int flags = 0;
			if (noTitleBar) { flags |= ImGuiWindowFlags_NoTitleBar; }
			if (noResize) { flags |= ImGuiWindowFlags_NoResize; }
			if (noMove) { flags |= ImGuiWindowFlags_NoMove; }
			if (noScrollbar) { flags |= ImGuiWindowFlags_NoScrollbar; }
			if (noCollapse) { flags |= ImGuiWindowFlags_NoCollapse; }
			if (autoResize) { flags |= ImGuiWindowFlags_AlwaysAutoResize; }
			if (noBackground) { flags |= ImGuiWindowFlags_NoBackground; }
			if (menuBar) { flags |= ImGuiWindowFlags_MenuBar; }
			if (horizontalScrollbar) { flags |= ImGuiWindowFlags_HorizontalScrollbar; }
			if (noBringToFrontOnFocus) { flags |= ImGuiWindowFlags_NoBringToFrontOnFocus; }
			if (noDocking) { flags |= ImGuiWindowFlags_NoDocking; }
			return flags;
		}
	};

	struct ChildOptions
	{
		Vec2 size { 0.0f, 0.0f };
		bool border = false;
		bool autoResizeX = false;
		bool autoResizeY = false;
		WindowOptions windowOptions {};

		[[nodiscard]] constexpr int ToChildFlags() const noexcept
		{
			int flags = 0;
			if (border) { flags |= ImGuiChildFlags_Borders; }
			if (autoResizeX) { flags |= ImGuiChildFlags_AutoResizeX; }
			if (autoResizeY) { flags |= ImGuiChildFlags_AutoResizeY; }
			return flags;
		}
	};

	struct TableOptions
	{
		bool resizable = false;
		bool reorderable = false;
		bool hideable = false;
		bool sortable = false;
		bool rowBg = true;
		bool borders = true;
		bool scrollX = false;
		bool scrollY = false;
		bool sizingStretchSame = true;
		Vec2 outerSize { 0.0f, 0.0f };

		[[nodiscard]] constexpr int ToImGuiFlags() const noexcept
		{
			int flags = 0;
			if (resizable) { flags |= ImGuiTableFlags_Resizable; }
			if (reorderable) { flags |= ImGuiTableFlags_Reorderable; }
			if (hideable) { flags |= ImGuiTableFlags_Hideable; }
			if (sortable) { flags |= ImGuiTableFlags_Sortable; }
			if (rowBg) { flags |= ImGuiTableFlags_RowBg; }
			if (borders) { flags |= ImGuiTableFlags_Borders; }
			if (scrollX) { flags |= ImGuiTableFlags_ScrollX; }
			if (scrollY) { flags |= ImGuiTableFlags_ScrollY; }
			if (sizingStretchSame) { flags |= ImGuiTableFlags_SizingStretchSame; }
			return flags;
		}
	};

	struct TreeNodeOptions
	{
		bool defaultOpen = false;
		bool framed = false;
		bool leaf = false;
		bool bullet = false;
		bool spanFullWidth = true;

		[[nodiscard]] constexpr int ToImGuiFlags() const noexcept
		{
			int flags = 0;
			if (defaultOpen) { flags |= ImGuiTreeNodeFlags_DefaultOpen; }
			if (framed) { flags |= ImGuiTreeNodeFlags_Framed; }
			if (leaf) { flags |= ImGuiTreeNodeFlags_Leaf; }
			if (bullet) { flags |= ImGuiTreeNodeFlags_Bullet; }
			if (spanFullWidth) { flags |= ImGuiTreeNodeFlags_SpanAvailWidth; }
			return flags;
		}
	};

	enum class ColorSlot : int
	{
		Text = ImGuiCol_Text,
		TextDisabled = ImGuiCol_TextDisabled,
		WindowBg = ImGuiCol_WindowBg,
		ChildBg = ImGuiCol_ChildBg,
		PopupBg = ImGuiCol_PopupBg,
		Border = ImGuiCol_Border,
		FrameBg = ImGuiCol_FrameBg,
		FrameBgHovered = ImGuiCol_FrameBgHovered,
		FrameBgActive = ImGuiCol_FrameBgActive,
		Button = ImGuiCol_Button,
		ButtonHovered = ImGuiCol_ButtonHovered,
		ButtonActive = ImGuiCol_ButtonActive,
		Header = ImGuiCol_Header,
		HeaderHovered = ImGuiCol_HeaderHovered,
		HeaderActive = ImGuiCol_HeaderActive
	};

	enum class StyleVarSlot : int
	{
		Alpha = ImGuiStyleVar_Alpha,
		WindowPadding = ImGuiStyleVar_WindowPadding,
		WindowRounding = ImGuiStyleVar_WindowRounding,
		ChildRounding = ImGuiStyleVar_ChildRounding,
		FramePadding = ImGuiStyleVar_FramePadding,
		FrameRounding = ImGuiStyleVar_FrameRounding,
		ItemSpacing = ImGuiStyleVar_ItemSpacing,
		ItemInnerSpacing = ImGuiStyleVar_ItemInnerSpacing,
		IndentSpacing = ImGuiStyleVar_IndentSpacing
	};

	// ---- Imperative RAII Scopes ----

	class [[nodiscard]] WindowScope : public detail::BasicScope<&ImGui::End, detail::ScopeEndPolicy::AlwaysEnd>
	{
	public:
		explicit WindowScope(const std::string_view title, const WindowOptions& opts = {})
			: BasicScope(ImGui::Begin(detail::NullTermView(title).CStr(), nullptr, opts.ToImGuiFlags()))
		{
		}

		WindowScope(const std::string_view title, bool& open, const WindowOptions& opts = {})
			: BasicScope(ImGui::Begin(detail::NullTermView(title).CStr(), &open, opts.ToImGuiFlags()))
		{
		}
	};

	class [[nodiscard]] ChildScope : public detail::BasicScope<&ImGui::EndChild, detail::ScopeEndPolicy::AlwaysEnd>
	{
	public:
		explicit ChildScope(const std::string_view id, const ChildOptions& opts = {})
			: BasicScope(ImGui::BeginChild(detail::NullTermView(id).CStr(), ImVec2(opts.size.x, opts.size.y), opts.ToChildFlags(), opts.windowOptions.ToImGuiFlags()))
		{
		}
	};

	class [[nodiscard]] MainMenuBarScope : public detail::BasicScope<&ImGui::EndMainMenuBar, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		MainMenuBarScope()
			: BasicScope(ImGui::BeginMainMenuBar())
		{
		}
	};

	class [[nodiscard]] MenuBarScope : public detail::BasicScope<&ImGui::EndMenuBar, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		MenuBarScope()
			: BasicScope(ImGui::BeginMenuBar())
		{
		}
	};

	class [[nodiscard]] MenuScope : public detail::BasicScope<&ImGui::EndMenu, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		explicit MenuScope(const std::string_view label, const bool enabled = true)
			: BasicScope(ImGui::BeginMenu(detail::NullTermView(label).CStr(), enabled))
		{
		}
	};

	class [[nodiscard]] TabBarScope : public detail::BasicScope<&ImGui::EndTabBar, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		explicit TabBarScope(const std::string_view id, const int flags = 0)
			: BasicScope(ImGui::BeginTabBar(detail::NullTermView(id).CStr(), flags))
		{
		}
	};

	class [[nodiscard]] TabItemScope : public detail::BasicScope<&ImGui::EndTabItem, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		explicit TabItemScope(const std::string_view label, const int flags = 0)
			: BasicScope(ImGui::BeginTabItem(detail::NullTermView(label).CStr(), nullptr, flags))
		{
		}

		TabItemScope(const std::string_view label, bool& open, const int flags = 0)
			: BasicScope(ImGui::BeginTabItem(detail::NullTermView(label).CStr(), &open, flags))
		{
		}
	};

	class [[nodiscard]] TreeNodeScope : public detail::BasicScope<&ImGui::TreePop, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		explicit TreeNodeScope(const std::string_view label, const TreeNodeOptions& opts = {})
			: BasicScope(ImGui::TreeNodeEx(detail::NullTermView(label).CStr(), opts.ToImGuiFlags()))
		{
		}
	};

	class [[nodiscard]] PopupScope : public detail::BasicScope<&ImGui::EndPopup, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		explicit PopupScope(const std::string_view id, const WindowOptions& opts = {})
			: BasicScope(ImGui::BeginPopup(detail::NullTermView(id).CStr(), opts.ToImGuiFlags()))
		{
		}
	};

	class [[nodiscard]] ModalScope : public detail::BasicScope<&ImGui::EndPopup, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		explicit ModalScope(const std::string_view title, const WindowOptions& opts = {})
			: BasicScope(ImGui::BeginPopupModal(detail::NullTermView(title).CStr(), nullptr, opts.ToImGuiFlags()))
		{
		}

		ModalScope(const std::string_view title, bool& open, const WindowOptions& opts = {})
			: BasicScope(ImGui::BeginPopupModal(detail::NullTermView(title).CStr(), &open, opts.ToImGuiFlags()))
		{
		}
	};

	class [[nodiscard]] TooltipScope : public detail::BasicScope<&ImGui::EndTooltip, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		TooltipScope()
			: BasicScope(ImGui::BeginTooltip())
		{
		}
	};

	class [[nodiscard]] ComboScope : public detail::BasicScope<&ImGui::EndCombo, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		ComboScope(const std::string_view label, const std::string_view preview, const int flags = 0)
			: BasicScope(ImGui::BeginCombo(detail::NullTermView(label).CStr(), detail::NullTermView(preview).CStr(), flags))
		{
		}
	};

	class [[nodiscard]] ListBoxScope : public detail::BasicScope<&ImGui::EndListBox, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		explicit ListBoxScope(const std::string_view label, const Vec2 size = { 0.0f, 0.0f })
			: BasicScope(ImGui::BeginListBox(detail::NullTermView(label).CStr(), ImVec2(size.x, size.y)))
		{
		}
	};

	class [[nodiscard]] GroupScope
	{
	public:
		GroupScope() noexcept { ImGui::BeginGroup(); }
		~GroupScope() noexcept { ImGui::EndGroup(); }

		GroupScope(const GroupScope&) = delete;
		GroupScope& operator=(const GroupScope&) = delete;
		GroupScope(GroupScope&&) = delete;
		GroupScope& operator=(GroupScope&&) = delete;
	};

	class [[nodiscard]] IdScope
	{
	public:
		explicit IdScope(const int id) noexcept { ImGui::PushID(id); }
		explicit IdScope(const std::string_view id) noexcept { ImGui::PushID(id.data(), id.data() + id.size()); }
		~IdScope() noexcept { ImGui::PopID(); }

		IdScope(const IdScope&) = delete;
		IdScope& operator=(const IdScope&) = delete;
		IdScope(IdScope&&) = delete;
		IdScope& operator=(IdScope&&) = delete;
	};

	class [[nodiscard]] StyleColorScope
	{
	public:
		StyleColorScope(const ColorSlot slot, const Color4 color) noexcept
		{
			ImGui::PushStyleColor(static_cast<int>(slot), ImVec4(color.r, color.g, color.b, color.a));
		}
		~StyleColorScope() noexcept { ImGui::PopStyleColor(); }

		StyleColorScope(const StyleColorScope&) = delete;
		StyleColorScope& operator=(const StyleColorScope&) = delete;
		StyleColorScope(StyleColorScope&&) = delete;
		StyleColorScope& operator=(StyleColorScope&&) = delete;
	};

	class [[nodiscard]] StyleVarScope
	{
	public:
		StyleVarScope(const StyleVarSlot slot, const float value) noexcept { ImGui::PushStyleVar(static_cast<int>(slot), value); }
		StyleVarScope(const StyleVarSlot slot, const Vec2 value) noexcept { ImGui::PushStyleVar(static_cast<int>(slot), ImVec2(value.x, value.y)); }
		~StyleVarScope() noexcept { ImGui::PopStyleVar(); }

		StyleVarScope(const StyleVarScope&) = delete;
		StyleVarScope& operator=(const StyleVarScope&) = delete;
		StyleVarScope(StyleVarScope&&) = delete;
		StyleVarScope& operator=(StyleVarScope&&) = delete;
	};

	class [[nodiscard]] DisabledScope
	{
	public:
		explicit DisabledScope(const bool disabled = true) noexcept { ImGui::BeginDisabled(disabled); }
		~DisabledScope() noexcept { ImGui::EndDisabled(); }

		DisabledScope(const DisabledScope&) = delete;
		DisabledScope& operator=(const DisabledScope&) = delete;
		DisabledScope(DisabledScope&&) = delete;
		DisabledScope& operator=(DisabledScope&&) = delete;
	};

	class [[nodiscard]] IndentScope
	{
	public:
		explicit IndentScope(const float width = 0.0f) noexcept
			: _width(width)
		{
			ImGui::Indent(_width);
		}
		~IndentScope() noexcept { ImGui::Unindent(_width); }

		IndentScope(const IndentScope&) = delete;
		IndentScope& operator=(const IndentScope&) = delete;
		IndentScope(IndentScope&&) = delete;
		IndentScope& operator=(IndentScope&&) = delete;

	private:
		float _width = 0.0f;
	};

	class [[nodiscard]] ItemWidthScope
	{
	public:
		explicit ItemWidthScope(const float width) noexcept { ImGui::PushItemWidth(width); }
		~ItemWidthScope() noexcept { ImGui::PopItemWidth(); }

		ItemWidthScope(const ItemWidthScope&) = delete;
		ItemWidthScope& operator=(const ItemWidthScope&) = delete;
		ItemWidthScope(ItemWidthScope&&) = delete;
		ItemWidthScope& operator=(ItemWidthScope&&) = delete;
	};

	class [[nodiscard]] DragDropSourceScope : public detail::BasicScope<&ImGui::EndDragDropSource, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		explicit DragDropSourceScope(const int flags = 0)
			: BasicScope(ImGui::BeginDragDropSource(flags))
		{
		}
	};

	class [[nodiscard]] DragDropTargetScope : public detail::BasicScope<&ImGui::EndDragDropTarget, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		DragDropTargetScope()
			: BasicScope(ImGui::BeginDragDropTarget())
		{
		}
	};

	class [[nodiscard]] ClipRectScope
	{
	public:
		ClipRectScope(const Vec2 clipMin, const Vec2 clipMax, const bool intersectWithCurrent = true) noexcept
		{
			ImGui::PushClipRect(ImVec2(clipMin.x, clipMin.y), ImVec2(clipMax.x, clipMax.y), intersectWithCurrent);
		}
		~ClipRectScope() noexcept { ImGui::PopClipRect(); }

		ClipRectScope(const ClipRectScope&) = delete;
		ClipRectScope& operator=(const ClipRectScope&) = delete;
		ClipRectScope(ClipRectScope&&) = delete;
		ClipRectScope& operator=(ClipRectScope&&) = delete;
	};

	class [[nodiscard]] TableScope : public detail::BasicScope<&ImGui::EndTable, detail::ScopeEndPolicy::EndIfOpen>
	{
	public:
		TableScope(const std::string_view id, const int columns, const TableOptions& opts = {})
			: BasicScope(ImGui::BeginTable(detail::NullTermView(id).CStr(), columns, opts.ToImGuiFlags(), ImVec2(opts.outerSize.x, opts.outerSize.y)))
		{
		}

		void SetupColumn(const std::string_view label, const int flags = 0, const float initWidth = 0.0f) const
		{
			ImGui::TableSetupColumn(detail::NullTermView(label).CStr(), flags, initWidth);
		}

		void HeadersRow() const noexcept { ImGui::TableHeadersRow(); }
		void NextRow() const noexcept { ImGui::TableNextRow(); }
		void NextColumn() const noexcept { ImGui::TableNextColumn(); }

		template<typename... ArgsT>
		void Row(const ArgsT&... cells) const
		{
			ImGui::TableNextRow();
			(
				[&](const auto& cell)
				{
					ImGui::TableNextColumn();
					if constexpr (std::is_convertible_v<decltype(cell), std::string_view>)
					{
						const std::string_view sv(cell);
						ImGui::TextUnformatted(sv.data(), sv.data() + sv.size());
					}
					else
					{
						const std::string s = std::to_string(cell);
						ImGui::TextUnformatted(s.data(), s.data() + s.size());
					}
				}(cells),
				...);
		}
	};

	// ---- Declarative Scoped Builders (Zero Begin/End) ----

	template<std::invocable FnT>
	void Window(const std::string_view title, const WindowOptions& opts, FnT&& body)
	{
		if (const auto scope = WindowScope(title, opts))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void Window(const std::string_view title, FnT&& body)
	{
		Window(title, WindowOptions {}, std::forward<FnT>(body));
	}

	template<std::invocable FnT>
	void Window(const std::string_view title, bool& open, const WindowOptions& opts, FnT&& body)
	{
		if (!open)
		{
			return;
		}
		if (const auto scope = WindowScope(title, open, opts))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void Child(const std::string_view id, const ChildOptions& opts, FnT&& body)
	{
		if (const auto scope = ChildScope(id, opts))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void MainMenuBar(FnT&& body)
	{
		if (const auto scope = MainMenuBarScope())
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void MenuBar(FnT&& body)
	{
		if (const auto scope = MenuBarScope())
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void Menu(const std::string_view label, FnT&& body, const bool enabled = true)
	{
		if (const auto scope = MenuScope(label, enabled))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void TabBar(const std::string_view id, FnT&& body)
	{
		if (const auto scope = TabBarScope(id))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void TabItem(const std::string_view label, FnT&& body)
	{
		if (const auto scope = TabItemScope(label))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void TabItem(const std::string_view label, const bool forceSelected, FnT&& body)
	{
		if (const auto scope = TabItemScope(label, forceSelected ? ImGuiTabItemFlags_SetSelected : 0))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable<const TableScope&> FnT>
	void Table(const std::string_view id, const int columns, const TableOptions& opts, FnT&& body)
	{
		if (const auto scope = TableScope(id, columns, opts))
		{
			std::forward<FnT>(body)(scope);
		}
	}

	template<std::invocable FnT>
	void TreeNode(const std::string_view label, const TreeNodeOptions& opts, FnT&& body)
	{
		if (const auto scope = TreeNodeScope(label, opts))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void CollapsingHeader(const std::string_view label, FnT&& body, const bool defaultOpen = false)
	{
		const int flags = defaultOpen ? ImGuiTreeNodeFlags_DefaultOpen : 0;
		if (ImGui::CollapsingHeader(detail::NullTermView(label).CStr(), flags))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void Popup(const std::string_view id, FnT&& body, const WindowOptions& opts = {})
	{
		if (const auto scope = PopupScope(id, opts))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void Modal(const std::string_view title, bool& open, FnT&& body, const WindowOptions& opts = {})
	{
		if (const auto scope = ModalScope(title, open, opts))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void Tooltip(FnT&& body)
	{
		if (const auto scope = TooltipScope())
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void Group(FnT&& body)
	{
		const GroupScope scope;
		std::forward<FnT>(body)();
	}

	template<std::invocable FnT>
	void Id(const int id, FnT&& body)
	{
		const IdScope scope(id);
		std::forward<FnT>(body)();
	}

	template<std::invocable FnT>
	void Id(const std::string_view id, FnT&& body)
	{
		const IdScope scope(id);
		std::forward<FnT>(body)();
	}

	template<std::invocable FnT>
	void StyleColor(const ColorSlot slot, const Color4 color, FnT&& body)
	{
		const StyleColorScope scope(slot, color);
		std::forward<FnT>(body)();
	}

	template<std::invocable FnT>
	void StyleVar(const StyleVarSlot slot, const float value, FnT&& body)
	{
		const StyleVarScope scope(slot, value);
		std::forward<FnT>(body)();
	}

	template<std::invocable FnT>
	void StyleVar(const StyleVarSlot slot, const Vec2 value, FnT&& body)
	{
		const StyleVarScope scope(slot, value);
		std::forward<FnT>(body)();
	}

	template<std::invocable FnT>
	void Disabled(const bool disabled, FnT&& body)
	{
		const DisabledScope scope(disabled);
		std::forward<FnT>(body)();
	}

	template<std::invocable FnT>
	void Indent(const float width, FnT&& body)
	{
		const IndentScope scope(width);
		std::forward<FnT>(body)();
	}

	template<std::invocable FnT>
	void ItemWidth(const float width, FnT&& body)
	{
		const ItemWidthScope scope(width);
		std::forward<FnT>(body)();
	}

	template<std::invocable FnT>
	void DragDropSource(FnT&& body, const int flags = 0)
	{
		if (const auto scope = DragDropSourceScope(flags))
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void DragDropTarget(FnT&& body)
	{
		if (const auto scope = DragDropTargetScope())
		{
			std::forward<FnT>(body)();
		}
	}

	template<std::invocable FnT>
	void ClipRect(const Vec2 clipMin, const Vec2 clipMax, FnT&& body, const bool intersectWithCurrent = true)
	{
		const ClipRectScope scope(clipMin, clipMax, intersectWithCurrent);
		std::forward<FnT>(body)();
	}

	inline void DockSpaceOverViewport(const bool passthruCentralNode = false) noexcept
	{
		const int flags = passthruCentralNode ? ImGuiDockNodeFlags_PassthruCentralNode : ImGuiDockNodeFlags_None;
		ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), flags);
	}
}	 // namespace ImVis
