// LockNote 2 — source-preserving Markdown table editing. GPL-2.0-or-later.
#pragma once

#include <optional>
#include "MarkdownEditing.h"
#include "MarkdownRanges.h"

namespace LockNote::MarkdownTable
{
	enum class Command
	{
		Insert, Next, Previous, RowAbove, RowBelow, DeleteRow, ColumnLeft, ColumnRight,
		DeleteColumn, SelectRow, SelectTable, DeleteTable, AlignLeft, AlignCenter, AlignRight, Format
	};

	// Rows include the header, never the Markdown delimiter line.
	struct Position { size_t row, column, rows, columns; };

	namespace Detail
	{
		enum class Align { Default, Left, Center, Right };

		// All views borrow the editor text for just one operation.
		struct Row
		{
			long start{}, end{};
			std::vector<long> bars;
			std::vector<std::wstring_view> cells;
		};

		struct Table
		{
			std::vector<Row> rows;
			Row rule;
			std::vector<Align> align;
			std::wstring_view indent;
		};

		inline constexpr auto MaxCells = Markdown::MaxRanges;
		inline constexpr auto Space = L" \t";

		inline std::wstring_view Trim(std::wstring_view text)
		{
			const auto i = text.find_first_not_of(Space);
			// A blank cell still has an insertion point between its padding.
			if (i == text.npos) return text.substr(text.empty() ? 0 : 1, 0);
			return text.substr(i, text.find_last_not_of(Space) - i + 1);
		}

		inline Row Split(std::wstring_view source, size_t start, size_t end)
		{
			Row row;
			row.start = static_cast<long>(start);
			row.end = static_cast<long>(end);
			auto line = Trim(source.substr(start, end - start));
			if (line.empty() || line.find_first_of(L"\n\0", 0, 2) != line.npos) return {};
			const long offset = static_cast<long>(line.data() - source.data());
			size_t left = 0;
			for (size_t i = 0; i < line.size(); ++i)
			{
				// Skip pairs of backslashes as well as escaped separators.
				if (line[i] == L'\\') { ++i; continue; }
				if (line[i] != L'|') continue;
				if (row.bars.size() > MaxCells) return {}; // One more outside pipe than cells.
				row.bars.push_back(offset + static_cast<long>(i));
				if (i) row.cells.push_back(Trim(line.substr(left, i - left)));
				left = i + 1;
			}
			if (!row.bars.empty() && left < line.size()) row.cells.push_back(Trim(line.substr(left)));
			return row;
		}

		inline bool Delimiters(Table& table)
		{
			for (auto value : table.rule.cells)
			{
				const bool left = value.starts_with(L':');
				if (left) value.remove_prefix(1);
				const bool right = value.ends_with(L':');
				if (right) value.remove_suffix(1);
				if (value.empty() || value.find_first_not_of(L'-') != value.npos) return false;
				table.align.push_back(left ? (right ? Align::Center : Align::Left) :
					right ? Align::Right : Align::Default);
			}
			return !table.align.empty() && table.align.size() <= MaxCells;
		}

		// Walk once, keeping only the current table. Reject an inconsistent
		// rectangle instead of dropping extra cells during a structural edit.
		template<class Visitor>
		bool Visit(std::wstring_view source, long through, Visitor&& visit)
		{
			if (source.size() > Markdown::MaxChars) return false;
			const auto endOf = [&](size_t at) { return (std::min)(source.find(L'\r', at), source.size()); };
			MarkdownEditing::Detail::Fence fence;
			size_t previous = source.npos;
			for (size_t at = 0; at < source.size(); )
			{
				const size_t end = endOf(at);
				const auto line = source.substr(at, end - at);
				const auto indent = line.find_first_not_of(L' ');
				const bool literal = fence.covers(line) || (indent != line.npos && (indent > 3 || line[indent] == L'\t'));
				if (literal && through >= static_cast<long>(at) && through <= static_cast<long>(end)) return false;
				const bool candidate = !literal && line.find(L'|') != line.npos;
				if (candidate && previous != source.npos && line.find_first_not_of(L" |\t:-") == line.npos)
				{
					Table table;
					table.rule = Split(source, at, end);
					if (Delimiters(table))
					{
						const auto columns = table.align.size();
						const auto first = previous;
						previous = source.npos;
						auto header = Split(source, first, at - 1);
						table.indent = source.substr(first, source.find_first_not_of(L' ', first) - first);
						bool valid = header.cells.size() == columns;
						table.rows.push_back(std::move(header));
						at = end + 1;
						while (at < source.size())
						{
							const auto last = endOf(at);
							const auto body = source.substr(at, last - at);
							const auto nonspace = body.find_first_not_of(L' ');
							if (nonspace > 3 || body[nonspace] == L'\t' || body[nonspace] == L'>' ||
								body.find(L'|') == body.npos || body.substr(nonspace).starts_with(L"```") ||
								body.substr(nonspace).starts_with(L"~~~")) break;
							if (valid)
							{
								auto row = Split(source, at, last);
								valid = row.cells.size() == columns && table.rows.size() < MaxCells / columns;
								if (valid) table.rows.push_back(std::move(row));
							}
							at = last + 1;
						}
						if (valid && !visit(table)) return true;
						if (through >= static_cast<long>(first) && through < static_cast<long>(at)) return false;
						continue;
					}
				}
				previous = candidate ? at : source.npos;
				if ((!candidate && static_cast<long>(end) >= through) || static_cast<long>(at) > through) break;
				at = end + 1;
			}
			return !fence.width;
		}

		inline bool ValidRange(std::wstring_view text, long first, long last)
		{
			const auto boundary = [&](size_t at) { return at == text.size() || !IS_LOW_SURROGATE(text[at]); };
			return text.size() <= Markdown::MaxChars && first >= 0 && last >= first &&
				static_cast<size_t>(last) <= text.size() && boundary(first) && boundary(last);
		}

		inline long End(const Table& table) { return (std::max)(table.rule.end, table.rows.back().end); }

		inline std::optional<Position> Find(std::wstring_view source, long first, long last, Table& table)
		{
			if (!ValidRange(source, first, last)) return {};
			const auto at = first ? source.rfind(L'\r', static_cast<size_t>(first) - 1) + 1 : 0;
			if (source.substr(at, source.find(L'\r', at) - at).find(L'|') == source.npos) return {};
			std::optional<Position> found;
			Visit(source, first, [&](Table& candidate) {
				if (first > End(candidate)) return true;
				const auto start = candidate.rows.front().start;
				if (first < start || last > End(candidate) ||
					!::WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, source.data() + start,
						End(candidate) - start, nullptr, 0, nullptr, nullptr)) return false;
				table = std::move(candidate);
				const bool rule = first >= table.rule.start && first <= table.rule.end;
				size_t row = 0, column = 0;
				while (!rule && row + 1 < table.rows.size() && first > table.rows[row].end) ++row;
				const auto& line = rule ? table.rule : table.rows[row];
				const size_t prefix = line.bars.size() == line.cells.size() + 1 ||
					line.bars.front() < line.cells.front().data() - source.data() ? 1 : 0;
				while (column + 1 < line.cells.size() && first > line.bars[column + prefix]) ++column;
				found = Position{ row, column, table.rows.size(), table.align.size() };
				return false;
			});
			return found;
		}

		// Monospace display columns, independent of RichEdit's UTF-16 offsets.
		inline size_t Width(std::wstring_view text)
		{
			size_t width = 0;
			bool join = false, regional = false;
			for (size_t i = 0; i < text.size(); ++i)
			{
				const auto ch = text[i];
				if (ch == 0x200D) { join = true; continue; }
				if (ch >= 0xFE00 && ch <= 0xFE0F) continue;
				if (IS_HIGH_SURROGATE(ch) && i + 1 < text.size() && IS_LOW_SURROGATE(text[i + 1]))
				{
					const auto code = 0x10000 + ((ch - 0xD800) << 10) + text[++i] - 0xDC00;
					const bool flag = code >= 0x1F1E6 && code <= 0x1F1FF;
					if (!join && !(flag && regional) && !(code >= 0x1F3FB && code <= 0x1F3FF))
						width += code >= 0x1F000 ? 2 : 1;
					regional = flag && !regional;
				}
				else
				{
					WORD type{};
					if (ch >= 0x300) ::GetStringTypeW(CT_CTYPE3, &ch, 1, &type);
					if (!join && !(type & C3_NONSPACING))
						width += (type & (C3_FULLWIDTH | C3_IDEOGRAPH)) ? 2 : 1;
					regional = false;
				}
				join = false;
			}
			return width;
		}

		inline std::optional<EditorPatch> Render(const Table& table, long start, long end, Position target,
			size_t limit, std::wstring_view prefix = {}, std::wstring_view suffix = {})
		{
			const auto columns = table.align.size();
			std::vector<size_t> widths;
			for (const auto align : table.align)
				widths.push_back(align == Align::Center ? 5 : align == Align::Default ? 3 : 4);

			size_t extra = 0;
			for (const auto& row : table.rows)
				for (size_t i = 0; i < columns; ++i)
				{
					const size_t width = Width(row.cells[i]);
					widths[i] = (std::max)(widths[i], width);
					if (row.cells[i].size() > width) extra += row.cells[i].size() - width;
				}
			// A single long cell can multiply the output size by the row count.
			// Bound that expansion before allocating, including on 32-bit Windows.
			size_t line = table.indent.size() + 2;
			for (const auto width : widths) line += width + 3;
			extra += prefix.size() + suffix.size();
			if (extra > limit || line > (limit - extra + 1) / (table.rows.size() + 1))
				return {};

			EditorPatch patch{start, end, {}, 0, 0};
			auto& out = patch.text;
			out.reserve(line * (table.rows.size() + 1) + extra - 1);
			out += prefix;
			for (size_t r = 0; r <= table.rows.size(); ++r)
			{
				if (r) out += L'\r';
				out += table.indent;
				out += L'|';
				const auto row = r ? r - 1 : 0;
				for (size_t c = 0; c < columns; ++c)
				{
					out += L' ';
					const auto align = table.align[c];
					if (r == 1)
					{
						const bool left = align == Align::Left || align == Align::Center;
						const bool right = align == Align::Right || align == Align::Center;
						if (left) out += L':';
						out.append(widths[c] - left - right, L'-');
						if (right) out += L':';
					}
					else
					{
						const auto value = table.rows[row].cells[c];
						const auto pad = widths[c] - Width(value);
						const auto before = align == Align::Center ? pad / 2 : align == Align::Right ? pad : 0;
						out.append(before, L' ');
						if (row == target.row && c == target.column)
						{
							patch.selectionStart = start + static_cast<long>(out.size());
							patch.selectionEnd = patch.selectionStart + static_cast<long>(value.size());
						}
						out += value;
						out.append(pad - before, L' ');
					}
					out += L" |";
				}
			}
			out += suffix;
			return patch;
		}
	}

	inline std::optional<Position> Locate(std::wstring_view source, long first, long last)
	{
		Detail::Table t;
		return Detail::Find(source, first, last, t);
	}

	inline std::optional<EditorPatch> Edit(std::wstring_view source, long first, long last, Command command,
		size_t rows = 3, size_t columns = 3)
	{
		using namespace Detail;
		Table table;
		if (command == Command::Insert)
		{
			if (!rows || !columns || rows > MaxCells / columns || !ValidRange(source, first, last) ||
				first != last || !Visit(source, first, [](Table&) { return true; })) return {};
			table.align.resize(columns);
			table.rows.resize(rows);
			for (auto& row : table.rows) row.cells.resize(columns);
			return Render(table, first, first, {}, Markdown::MaxChars - source.size(),
				first && source[first - 1] != L'\r' ? L"\r" : L"",
				static_cast<size_t>(last) == source.size() || source[last] != L'\r' ? L"\r" : L"");
		}

		auto pos = Find(source, first, last, table);
		if (!pos) return {};
		auto& [r, c, height, width] = *pos;
		const long start = table.rows.front().start, end = End(table);
		const auto& selected = table.rows[r];
		const auto cell = selected.cells[c];
		const auto offset = static_cast<long>(cell.data() - source.data());
		const auto rowAt = [&](size_t i) { return table.rows.begin() + static_cast<ptrdiff_t>(i); };
		// Once Tab belongs to a table, never pass it to the native editor:
		// it would replace the current selection with a literal tab.
		const auto navigate = [&]() -> EditorPatch
		{
			if (r >= height) return {first, first, {}, first, last};
			const auto target = table.rows[r].cells[c];
			const auto at = static_cast<long>(target.data() - source.data());
			return {first, first, {}, at, at + static_cast<long>(target.size())};
		};
		switch (command)
		{
		case Command::SelectTable: return EditorPatch{first, first, {}, start, end};
		case Command::SelectRow: return EditorPatch{first, first, {}, selected.start, selected.end};
		case Command::DeleteTable: return EditorPatch{start, end, {}, start, start};
		case Command::Next:
			if (++c == width) { c = 0; ++r; }
			if (r < height) break;
			[[fallthrough]];
		case Command::RowAbove: case Command::RowBelow:
			if (height >= MaxCells / width)
			{
				if (command == Command::Next) return navigate();
				return {};
			}
			if (command == Command::RowBelow) ++r;
			table.rows.insert(rowAt(r), Row{})->cells.resize(width);
			break;
		case Command::Previous:
			if (c) --c;
			else if (r) { --r; c = width - 1; }
			break;
		case Command::DeleteRow:
			if (height == 1) return {};
			table.rows.erase(rowAt(r));
			if (r == height - 1) --r;
			break;
		case Command::ColumnLeft: case Command::ColumnRight:
			if (width >= MaxCells / height) return {};
			if (command == Command::ColumnRight) ++c;
			table.align.insert(table.align.begin() + static_cast<ptrdiff_t>(c), Align::Default);
			for (auto& row : table.rows)
				row.cells.insert(row.cells.begin() + static_cast<ptrdiff_t>(c), std::wstring_view{});
			break;
		case Command::DeleteColumn:
			if (width == 1) return {};
			table.align.erase(table.align.begin() + static_cast<ptrdiff_t>(c));
			for (auto& row : table.rows) row.cells.erase(row.cells.begin() + static_cast<ptrdiff_t>(c));
			if (c == width - 1) --c;
			break;
		case Command::AlignLeft: table.align[c] = Align::Left; break;
		case Command::AlignCenter: table.align[c] = Align::Center; break;
		case Command::AlignRight: table.align[c] = Align::Right; break;
		case Command::Format: break;
		default: return {};
		}

		const size_t limit = Markdown::MaxChars - source.size() + (end - start);
		auto patch = Render(table, start, end, *pos, limit);
		if (!patch && (command == Command::Next || command == Command::Previous)) return navigate();
		if (!patch) return {};
		if ((command == Command::Format || command == Command::AlignLeft ||
			command == Command::AlignCenter || command == Command::AlignRight) &&
			first >= offset && last <= offset + static_cast<long>(cell.size()))
		{
			patch->selectionEnd = patch->selectionStart + (last - offset);
			patch->selectionStart += first - offset;
		}
		if (source.substr(start, end - start) == patch->text)
		{
			SecureZeroMemory(patch->text.data(), patch->text.size() * sizeof(wchar_t));
			return EditorPatch{first, first, {}, patch->selectionStart, patch->selectionEnd};
		}
		return patch;
	}
}
