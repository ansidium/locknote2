// LockNote 2 — visual table layout over editable Markdown. GPL-2.0-or-later.
#pragma once

#include <richedit.h>
#include <tom.h>
#include "MarkdownTable.h"

namespace LockNote::MarkdownTable
{
	class View
	{
		// Keep positions and measurements only. The source copy can be wiped
		// as soon as the rest of the Markdown has been parsed.
		struct Space { long at; float columns; };
		struct Line
		{
			std::vector<long> bars;
			std::vector<Space> gaps;
			size_t header{};
			long end{}, ruleEnd{};
			bool lastRow{};
		};
		std::vector<Line> lines;
		long activeRule{-1};

		static COLORREF Header(COLORREF paper, COLORREF accent)
		{
			return DialogStyle::BlendColors(paper, accent, 28);
		}

		long ruleAt(CHARRANGE selection) const
		{
			const auto row = std::lower_bound(lines.begin(), lines.end(), selection.cpMin,
				[](const Line& line, long at) { return (std::max)(line.end, line.ruleEnd) < at; });
			return row != lines.end() && row->end < selection.cpMin && selection.cpMax <= row->ruleEnd ?
				row->ruleEnd : -1;
		}

		static size_t WidthBetween(std::wstring_view text, const Detail::Row& row, size_t i)
		{
			const long first = row.bars[i] + 1;
			return Detail::Width(text.substr(first, row.bars[i + 1] - first));
		}

	public:
		bool empty() const { return lines.empty(); }
		void clear() { lines.clear(); activeRule = -1; }
		bool selectionChanged(CHARRANGE selection) const { return ruleAt(selection) != activeRule; }

		void parse(std::wstring_view text)
		{
			clear();
			if (text.find(L'|') == text.npos) return;
			size_t budget = Markdown::MaxRanges;
			Detail::Visit(text, LONG_MAX, [&](Detail::Table& table)
			{
				const size_t columns = table.align.size();
				const size_t cost = (columns + 1) * table.rows.size();
				if (cost > budget) return false;
				// Only draw complete boxes. A partially typed row, or a table
				// without outside pipes, remains fully editable plain text.
				std::vector<size_t> width(columns, 9);
				for (const auto& row : table.rows)
				{
					if (row.bars.size() != columns + 1 ||
						text.substr(row.start, row.end - row.start).find(L'\t') != text.npos) return true;
					for (size_t i = 0; i < columns; ++i)
						width[i] = (std::max)(width[i], WidthBetween(text, row, i));
				}
				budget -= cost;
				const size_t header = lines.size();
				for (auto& row : table.rows)
				{
					Line line;
					line.header = header;
					line.end = row.end;
					line.lastRow = &row == &table.rows.back();
					if (&row == &table.rows.front()) line.ruleEnd = table.rule.end;
					for (size_t i = 0; i < columns; ++i)
					{
						const auto extra = static_cast<float>(width[i] - WidthBetween(text, row, i));
						if (!extra) continue;
						const long left = row.bars[i], right = row.bars[i + 1];
						const auto align = table.align[i];
						const auto before = align == Detail::Align::Right ? extra :
							align == Detail::Align::Center ? extra / 2 : 0;
						// Expand padding, never an individual UTF-16 surrogate.
						if (right - left < 3 || text[right - 1] != L' ')
							line.gaps.push_back({left, extra});
						else
						{
							if (before) line.gaps.push_back({left, before});
							if (before < extra) line.gaps.push_back({right - 1, extra - before});
						}
					}
					line.bars = std::move(row.bars);
					lines.push_back(std::move(line));
				}
				return true;
			});
		}

		void style(ITextRange* span, int points, COLORREF ink, COLORREF paper, COLORREF accent,
			CHARRANGE selection, bool reparse)
		{
			if (empty()) return;
			const auto show = ruleAt(selection);
			if (!reparse && show == activeRule) return;
			const CComBSTR face(L"Consolas");
			const auto heading = Header(paper, accent);
			// Consolas' advance is 1126 / 2048 em. TOM takes point units,
			// so RichEdit also scales this temporary padding with its zoom.
			constexpr float advance = 1126.0f / 2048;
			const auto font = [&](long start, long end) {
				CComPtr<ITextFont> f;
				if (SUCCEEDED(span->SetRange(start, end))) span->GetFont(&f);
				return f;
			};
			for (const auto& line : lines)
			{
				// Collapse the rule visually, keeping its text on the clipboard.
				// Arrow keys can still enter the line and edit the actual delimiters.
				if (line.ruleEnd && (reparse || line.ruleEnd == show || line.ruleEnd == activeRule))
					if (auto f = font(line.end + 1, line.ruleEnd + !line.lastRow))
					{
						const bool editing = line.ruleEnd == show;
						f->SetSize(editing ? static_cast<float>(points) : 2.0f);
						f->SetForeColor(editing ? ink : paper);
					}
				if (!reparse) continue;
				const long first = line.bars.front(), last = line.bars.back();
				if (auto f = font(first, last + 1))
				{
					f->SetName(face);
					if (line.ruleEnd)
					{
						f->SetBold(tomTrue);
						f->SetBackColor(heading);
					}
				}
				for (long at : line.bars)
					if (auto f = font(at, at + 1)) f->SetForeColor(line.ruleEnd ? heading : paper);
				for (const auto& gap : line.gaps)
					if (auto f = font(gap.at, gap.at + 1))
						f->SetSpacing(gap.columns * points * advance);
			}
			activeRule = show;
		}

		void draw(HWND editor, HDC dc, COLORREF accent, COLORREF paper, COLORREF border) const
		{
			if (empty() || !dc) return;
			RECT bounds{};
			::SendMessageW(editor, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&bounds));
			const POINTL top{bounds.left, bounds.top};
			const auto visible = ::SendMessageW(editor, EM_CHARFROMPOS, 0, reinterpret_cast<LPARAM>(&top));
			const auto point = [editor](long offset) {
				POINTL p{};
				::SendMessageW(editor, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&p), offset);
				return p;
			};
			const int state = ::SaveDC(dc);
			if (!state) return;
			::IntersectClipRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
			::SelectObject(dc, ::GetStockObject(DC_PEN));
			::SetDCPenColor(dc, border);
			::SetDCBrushColor(dc, Header(paper, accent));
			// A fallback glyph (e.g. emoji) can be wider than two fixed-pitch
			// advances. Use one set of grid lines for the entire table.
			size_t header = lines.size();
			std::vector<long> edges;
			auto row = std::lower_bound(lines.begin(), lines.end(), visible,
				[](const Line& line, LRESULT at) { return line.bars.back() < at; });
			for (; row != lines.end(); ++row)
			{
				const auto first = point(row->bars.front()), last = point(row->bars.back());
				if (first.y >= bounds.bottom) break;
				if (first.y != last.y) continue; // Wrapped rows have no single baseline.
				if (row->header != header)
				{
					header = row->header;
					edges.clear();
					const auto& bars = lines[header].bars;
					const auto left = point(bars.front()), right = point(bars.back());
					const long end = point(bars.back() + 1).x;
					if (left.y != right.y || end <= right.x || right.x <= left.x) continue;
					const long half = (end - right.x) / 2;
					edges.reserve(bars.size());
					edges.push_back(left.x);
					for (size_t i = 1; i + 1 < bars.size(); ++i) edges.push_back(point(bars[i]).x + half);
					edges.push_back(end - 1);
				}
				if (edges.empty()) continue;
				const bool bottomEdge = row->lastRow || row->ruleEnd == activeRule;
				const long next = row->ruleEnd && !bottomEdge ? row->ruleEnd + 1 : row->end + 1;
				long bottom = point(next).y;
				if (bottom <= first.y)
				{
					if (row == lines.begin() || row->ruleEnd) continue;
					const auto previous = point((row - 1)->bars.back());
					bottom = first.y + (first.y - previous.y);
				}
				const auto left = edges.front(), right = edges.back() + 1;
				if (row->ruleEnd && !bottomEdge)
				{
					const RECT gap{left, point(row->end + 1).y, right, bottom};
					::FillRect(dc, &gap, static_cast<HBRUSH>(::GetStockObject(DC_BRUSH)));
				}
				::MoveToEx(dc, left, first.y, nullptr);
				::LineTo(dc, right, first.y);
				if (bottomEdge)
				{
					::MoveToEx(dc, left, bottom - 1, nullptr);
					::LineTo(dc, right, bottom - 1);
				}
				for (long x : edges)
				{
					::MoveToEx(dc, x, first.y, nullptr);
					::LineTo(dc, x, bottom);
				}
			}
			::RestoreDC(dc, state);
		}
	};
}
