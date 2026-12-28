// LockNote 2 — Markdown line edits in Rich Edit's UTF-16, CR-delimited text. GPL-2.0-or-later.
#pragma once

#include <algorithm>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include "EditorPatch.h"

namespace LockNote::MarkdownEditing
{
	enum class Action { Enter, Indent, Outdent, Paragraph, H1, H2, H3, H4, H5, H6, Bullet, Number, Task };

	namespace Detail
	{
		using View = std::wstring_view;

		inline size_t SkipSpace(View line, size_t i = 0)
		{
			while (i < line.size() && (line[i] == L' ' || line[i] == L'\t')) ++i;
			return i;
		}

		struct Prefix
		{
			Action kind{ Action::Paragraph };
			size_t indent{}, body{}, digits{}, check{};
			unsigned number{};

			bool list() const { return kind == Action::Bullet || kind == Action::Number || kind == Action::Task; }
		};

		inline Prefix ReadPrefix(View line)
		{
			Prefix p;
			p.indent = p.body = SkipSpace(line);
			size_t i = p.indent;
			if (i == line.size()) return p;
			if (line[i] == L'#')
			{
				while (i < line.size() && line[i] == L'#') ++i;
				if (i - p.indent <= 6 && (i == line.size() || SkipSpace(line, i) != i))
				{
					p.kind = static_cast<Action>(static_cast<int>(Action::Paragraph) + static_cast<int>(i - p.indent));
					p.body = SkipSpace(line, i);
				}
				return p;
			}
			if (line[i] == L'-' || line[i] == L'+' || line[i] == L'*')
				++i;
			else
			{
				while (i < line.size() && i - p.indent < 9 && line[i] >= L'0' && line[i] <= L'9')
					p.number = 10 * p.number + static_cast<unsigned>(line[i++] - L'0');
				p.digits = i - p.indent;
				if (!p.digits || i == line.size() || (line[i] != L'.' && line[i] != L')')) return p;
				++i;
			}
			const auto body = SkipSpace(line, i);
			if (body == i) return p; // Leave dates, signs and ordinary prose alone.
			p.kind = p.digits ? Action::Number : Action::Bullet;
			p.body = body;
			if (body + 3 <= line.size() && line[body] == L'[' && line[body + 2] == L']' &&
				(line[body + 1] == L' ' || line[body + 1] == L'x' || line[body + 1] == L'X') &&
				(body + 3 == line.size() || SkipSpace(line, body + 3) != body + 3))
			{
				p.kind = Action::Task;
				p.check = body + 1;
				p.body = SkipSpace(line, body + 3);
			}
			return p;
		}

		// Track the delimiter and its length, so shorter runs inside a sample stay literal.
		struct Fence
		{
			wchar_t delimiter{};
			size_t width{};
			size_t quotes{};

			bool covers(View line)
			{
				size_t i = SkipSpace(line);
				size_t depth{};
				while (i < line.size() && line[i] == L'>')
				{
					++depth;
					i = SkipSpace(line, i + 1);
				}
				if (width && depth > quotes) return true;
				if (width && depth < quotes) width = 0;
				if (!width && i < line.size() && line[i] != L'`' && line[i] != L'~')
				{
					const auto prefix = ReadPrefix(line.substr(i));
					if (!prefix.list()) return false;
					i += prefix.body;
				}
				if (i == line.size() || (line[i] != L'`' && line[i] != L'~')) return width != 0;
				const auto ch = line[i];
				const size_t start = i;
				while (i < line.size() && line[i] == ch) ++i;
				if (width)
				{
					if (ch == delimiter && i - start >= width && SkipSpace(line, i) == line.size()) width = 0;
					return true;
				}
				if (i - start < 3 || (ch == L'`' && line.find(ch, i) != View::npos)) return false;
				delimiter = ch;
				width = i - start;
				quotes = depth;
				return true;
			}
		};

		inline bool ThematicBreak(View text)
		{
			if (text.empty() || (text[0] != L'-' && text[0] != L'*' && text[0] != L'_')) return false;
			size_t count{};
			for (wchar_t c : text)
				if (c == text[0]) ++count;
				else if (c != L' ' && c != L'\t') return false;
			return count >= 3;
		}

		inline std::optional<EditorPatch> Continue(View line, const Prefix& p, long start, long first, long last)
		{
			if (!p.list() || first < start + static_cast<long>(p.body)) return std::nullopt;
			if (line.size() == p.body) return EditorPatch{ start, first, {}, start, start };
			if (p.number == 999999999) return std::nullopt;
			std::wstring next = L"\r";
			next.append(line.substr(0, p.body));
			if (p.check) next[1 + p.check] = L' ';
			if (p.digits)
			{
				auto n = std::to_wstring(p.number + 1);
				if (n.size() < p.digits) n.insert(0, p.digits - n.size(), L'0');
				next.replace(1 + p.indent, p.digits, n);
			}
			const long caret = first + static_cast<long>(next.size());
			return EditorPatch{ first, last, std::move(next), caret, caret };
		}
	}

	struct ListStatus
	{
		Action kind{Action::Paragraph};
		bool indent{}, outdent{};
	};

	// All ranges are half-open. Return one contiguous replacement, including only
	// the intervening text between changed prefixes, for one undoable operation.
	inline std::optional<EditorPatch> Edit(std::wstring_view source, long first, long last, Action action, ListStatus* status = nullptr)
	{
		using namespace Detail;
		// Leave room for the longest prefix on every line in a signed Rich Edit offset.
		if (first < 0 || last < first || static_cast<size_t>(last) > source.size() ||
			source.size() > static_cast<size_t>((std::numeric_limits<long>::max)()) / 10) return std::nullopt;

		const auto lineAt = [&](size_t at) { return source.substr(at, source.find(L'\r', at) - at); };
		const size_t begin = first ? source.rfind(L'\r', static_cast<size_t>(first) - 1) + 1 : 0;
		const auto line = lineAt(begin);
		const bool single = static_cast<size_t>(last) <= begin + line.size();
		if (action == Action::Enter && !single) return std::nullopt;
		if (single && (action == Action::Indent || action == Action::Outdent || action == Action::Enter) && !ReadPrefix(line).list()) return std::nullopt;

		Fence fence;
		if (source.substr(0, begin).find_first_of(L"`~") != View::npos)
			for (size_t at = 0; at < begin;)
			{
				const auto before = lineAt(at);
				fence.covers(before);
				at += before.size() + 1;
			}

		if (action == Action::Enter)
		{
			const auto p = ReadPrefix(line);
			if (fence.covers(line) || ThematicBreak(line.substr(p.indent))) return std::nullopt;
			return Continue(line, p, static_cast<long>(begin), first, last);
		}

		// An end at column zero belongs to the previous line. Empty paragraphs
		// inside a selection remain separators instead of becoming list items.
		const auto visit = [&](auto apply)
		{
			auto state = fence;
			size_t at = begin;
			do
			{
				const auto row = lineAt(at);
				const auto p = ReadPrefix(row);
				if (!state.covers(row) && (p.indent < row.size() || single) &&
					!ThematicBreak(row.substr(p.indent))) apply(at, row, p);
				at += row.size() + 1;
			} while (at < static_cast<size_t>(last));
		};

		if (status)
		{
			bool firstRow = true;
			visit([&](size_t, View, const Prefix& p) {
				if (firstRow) status->kind = p.kind;
				else if (status->kind != p.kind) status->kind = Action::Paragraph;
				firstRow = false;
				status->indent |= p.list();
				status->outdent |= p.list() && p.indent > 0;
			});
			return std::nullopt;
		}
		const bool indent = action == Action::Indent || action == Action::Outdent;
		const bool list = action == Action::Bullet || action == Action::Number || action == Action::Task;
		bool remove = list;
		if (list) visit([&](size_t, View, const Prefix& p) { if (p.kind != action) remove = false; });

		EditorPatch edit{ -1, -1, {}, first, last };
		const auto replace = [&](size_t at, size_t length, View text)
		{
			if (source.substr(at, length) == text) return;
			const long pos = static_cast<long>(at);
			if (edit.start < 0) edit.start = edit.end = pos;
			const auto adjust = [&](long original, long& result)
			{
				if (original < pos || (first != last && original == first && first == pos)) return;
				result += static_cast<long>(text.size()) - (std::min)(original - pos, static_cast<long>(length));
			};
			adjust(first, edit.selectionStart);
			adjust(last, edit.selectionEnd);
			const auto previous = static_cast<size_t>(edit.end);
			edit.text.append(source.substr(previous, at - previous));
			edit.text.append(text);
			edit.end = static_cast<long>(at + length);
		};

		unsigned index{};
		visit([&](size_t at, View row, const Prefix& p)
		{
			if (indent)
			{
				if (!p.list()) return;
				if (action == Action::Indent) replace(at, 0, L"    ");
				else if (p.indent)
				{
					size_t count{};
					while (count < p.indent && count < 4 && row[count++] != L'\t') {}
					replace(at, count, {});
				}
				return;
			}
			std::wstring marker;
			if (!remove)
			{
				if (action == Action::Number) marker = std::to_wstring(++index) + L". ";
				else if (action == Action::Bullet || action == Action::Task)
				{
					if (action == p.kind) return;
					marker = action == Action::Task ? L"- [ ] " : L"- ";
				}
				else if (action >= Action::H1 && action <= Action::H6)
				{
					marker.assign(static_cast<size_t>(action) - static_cast<size_t>(Action::Paragraph), L'#');
					marker += L' ';
				}
			}
			replace(at + p.indent, p.body - p.indent, marker);
		});
		if (edit.start < 0) return std::nullopt;
		return edit;
	}

	inline ListStatus InspectLists(std::wstring_view source, long first, long last)
	{
		ListStatus result;
		Edit(source, first, last, Action::Paragraph, &result);
		return result;
	}
}
