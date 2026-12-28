// LockNote 2 — map native editor commands to Markdown operations. GPL-2.0-or-later.
#pragma once
#include "EditorTools.h"
#include "MarkdownEditing.h"
#include "MarkdownTable.h"

namespace LockNote
{
	inline std::optional<EditorPatch> GetMarkdownPatch(std::wstring_view source, long first, long last, int id, bool backwards)
	{
		using A = MarkdownEditing::Action;
		using C = MarkdownTable::Command;
		const auto lines = [&](A action) { return MarkdownEditing::Edit(source, first, last, action); };
		if (id == VK_RETURN) return lines(A::Enter);
		if (id == VK_TAB)
		{
			if (auto patch = MarkdownTable::Edit(source, first, last, backwards ? C::Previous : C::Next))
				return patch;
			return lines(backwards ? A::Outdent : A::Indent);
		}
		if (id >= ID_MD_INDENT && id <= ID_MD_TASK)
		{
			constexpr A actions[]{ A::Indent, A::Outdent, A::Paragraph, A::H1, A::H2, A::H3,
				A::H4, A::H5, A::H6, A::Bullet, A::Number, A::Task };
			static_assert(std::size(actions) == ID_MD_TASK - ID_MD_INDENT + 1);
			return lines(actions[id - ID_MD_INDENT]);
		}
		if (id >= ID_MD_GRID_FIRST && id <= ID_MD_GRID_LAST)
		{
			const size_t cell = id - ID_MD_GRID_FIRST;
			// Insert after the selection. Never overwrite selected note text.
			return MarkdownTable::Edit(source, last, last, C::Insert, cell / EditorTools::Grid + 1, cell % EditorTools::Grid + 1);
		}
		if (id >= ID_MD_ROW_ABOVE && id <= ID_MD_DELETE_TABLE)
		{
			constexpr C actions[]{ C::RowAbove, C::RowBelow, C::DeleteRow, C::ColumnLeft, C::ColumnRight,
				C::DeleteColumn, C::SelectRow, C::SelectTable, C::AlignLeft, C::AlignCenter, C::AlignRight,
				C::Format, C::DeleteTable };
			static_assert(std::size(actions) == ID_MD_DELETE_TABLE - ID_MD_ROW_ABOVE + 1);
			return MarkdownTable::Edit(source, first, last, actions[id - ID_MD_ROW_ABOVE]);
		}
		return {};
	}
}
