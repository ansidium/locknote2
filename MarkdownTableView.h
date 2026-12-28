// LockNote 2 — visual table layout over editable Markdown. GPL-2.0-or-later.
#pragma once

#include <cmath>
#include <richedit.h>
#include <tom.h>
#include "MarkdownTable.h"

namespace LockNote::MarkdownTable
{
	class View
	{
		// Positions and measurements only. No copies of note text survive parsing.
		struct Cell { long first, end; size_t width; };
		struct Line
		{
			std::vector<long> bars;
			std::vector<Cell> cells;
			size_t grid{}, fixed{}, indent{};
			long end{}, ruleEnd{};
			bool lastRow{};
		};

		static constexpr size_t Preferred = 9;
		// Advance of a Consolas cell, in em. TOM takes spacing in points.
		static constexpr float Advance = 1126.0f / 2048;

		struct Grid
		{
			size_t header{}, reference{}, indent{}, full{}, compact{};
			std::vector<size_t> widths, tracks;
			std::vector<Detail::Align> align;
			bool changed{}, tinted{};

			bool fluid() const { return tracks.size() < widths.size(); }

			// First try the preferred padding, then just enough for the
			// content. If only the last column overflows, let it wrap.
			std::vector<size_t> fit(size_t capacity, const std::vector<Line>& rows) const
			{
				auto result = widths;
				if (compact <= capacity && capacity < full) return result;
				const auto reserve = (std::max)(Preferred, capacity / 3);
				if (full > capacity) result.pop_back();
				if (full <= capacity || full - (std::max)(Preferred, widths.back()) + reserve <= capacity)
					for (auto& width : result) width = (std::max)(Preferred, width);
				else if (compact - widths.back() + reserve > capacity)
				{
					// A long value in a leading column mustn't push all
					// following labels onto another line in every record.
					const auto share = capacity > indent + 1 ? (capacity - indent - 1) / widths.size() : 0;
					const auto limit = share ? share - 1 : 0;
					std::fill(result.begin(), result.end(), (std::min)(Preferred, limit));
					for (size_t j = header; ; ++j)
					{
						for (size_t i = 0; i < result.size(); ++i)
							if (rows[j].cells[i].width <= limit)
								result[i] = (std::max)(result[i], rows[j].cells[i].width);
						if (rows[j].lastRow) break;
					}
				}
				return result;
			}
		};

		std::vector<Line> lines;
		std::vector<Grid> grids;
		long activeRule{-1}, textEnd{}, em{};
		size_t available{};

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

	public:
		bool empty() const { return lines.empty(); }
		void clear() { lines.clear(); grids.clear(); activeRule = -1; available = 0; }

		void parse(std::wstring_view text)
		{
			clear();
			if (text.find(L'|') == text.npos) return;
			textEnd = static_cast<long>(text.size());
			size_t budget = Markdown::MaxRanges;
			Detail::Visit(text, LONG_MAX, [&](Detail::Table& table)
			{
				const size_t columns = table.align.size();
				const size_t cost = (columns + 1) * table.rows.size();
				if (cost > budget) return false;
				for (const auto& row : table.rows)
					if (row.bars.size() != columns + 1 ||
						text.substr(row.start, row.end - row.start).find(L'\t') != text.npos) return true;
				budget -= cost;
				auto& grid = grids.emplace_back();
				grid.header = lines.size();
				grid.indent = table.indent.size();
				grid.align = std::move(table.align);
				grid.widths.resize(columns);
				for (auto& row : table.rows)
				{
					auto& line = lines.emplace_back();
					line.grid = grids.size() - 1;
					line.end = row.end;
					line.lastRow = &row == &table.rows.back();
					if (&row == &table.rows.front()) line.ruleEnd = table.rule.end;
					line.bars = std::move(row.bars);
					line.cells.reserve(columns);
					for (size_t i = 0; i < columns; ++i)
					{
						const long left = line.bars[i] + 1, right = line.bars[i + 1];
						const auto first = static_cast<long>(row.cells[i].data() - text.data());
						const auto end = first + static_cast<long>(row.cells[i].size());
						// Tab may have padded every row to the longest one.
						// Measure the value and at most one space per side.
						const auto width = Detail::Width(row.cells[i]) + (first > left) + (end < right);
						line.cells.push_back({first, end, width});
						grid.widths[i] = (std::max)(grid.widths[i], width);
					}
				}
				grid.full = grid.compact = grid.indent + columns + 1;
				for (auto width : grid.widths)
				{
					grid.full += (std::max)(Preferred, width);
					grid.compact += width;
				}
				return true;
			});
		}

		// On a resize or zoom, reuse the offsets and only restyle tables
		// which actually cross a layout boundary.
		bool layout(HWND editor, HFONT font, bool wrap, CHARRANGE selection, bool reparse)
		{
			if (empty()) return false;
			RECT bounds{};
			::SendMessageW(editor, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&bounds));
			LOGFONTW face{};
			::GetObjectW(font, sizeof(face), &face);
			UINT num{}, den{};
			::SendMessageW(editor, EM_GETZOOM, reinterpret_cast<WPARAM>(&num), reinterpret_cast<LPARAM>(&den));
			em = (std::max)(1, ::MulDiv(std::abs(face.lfHeight), num ? num : 1, den ? den : 1));
			const auto advance = (std::max)(1L, static_cast<long>(std::ceil(em * Advance)));
			const size_t capacity = wrap ? static_cast<size_t>((std::max)(0L,
				(bounds.right - bounds.left) / advance - 1)) : SIZE_MAX;
			bool changed = activeRule != ruleAt(selection);
			if (!reparse && available == capacity) return changed;
			available = capacity;
			for (auto& grid : grids)
			{
				auto next = grid.fit(capacity, lines);
				grid.changed = reparse || next != grid.tracks;
				if (grid.changed)
				{
					grid.tracks = std::move(next);
					grid.reference = grid.header;
					for (size_t j = grid.header; ; ++j)
					{
						auto& row = lines[j];
						size_t start = grid.indent + 2;
						row.fixed = 0;
						for (auto width : grid.tracks)
						{
							if (row.cells[row.fixed].width > width) break;
							++row.fixed;
							start += width + 1;
						}
						// A wrapped row keeps its common leading columns.
						row.indent = grid.fluid() ? start : 0;
						// RichEdit rounds the width of each glyph to pixels.
						// Prefer a row with real text over stretched spaces.
						const auto& ref = lines[grid.reference];
						if (row.fixed > ref.fixed || (row.fixed == ref.fixed &&
							row.end - row.bars.front() > ref.end - ref.bars.front())) grid.reference = j;
						if (row.lastRow) break;
					}
				}
				const auto& title = lines[grid.header];
				const bool tint = !grid.fluid() || (title.fixed == grid.tracks.size() &&
					title.indent + title.cells.back().width + 2 <= capacity);
				grid.changed |= tint != grid.tinted;
				grid.tinted = tint;
				changed |= grid.changed;
			}
			return changed;
		}

		void style(ITextRange* span, int points, COLORREF ink, COLORREF paper, COLORREF accent,
			CHARRANGE selection, bool reparse)
		{
			if (empty()) return;
			const auto show = ruleAt(selection);
			const CComBSTR face(L"Consolas");
			const auto heading = Header(paper, accent);
			const float step = points * Advance;
			const auto font = [&](long start, long end) {
				CComPtr<ITextFont> f;
				if (SUCCEEDED(span->SetRange(start, end))) span->GetFont(&f);
				return f;
			};
			const auto space = [&](long first, long end, float amount) {
				if (first < end)
					if (auto f = font(first, end)) f->SetSpacing(amount);
			};
			const auto padding = [&](long first, long end, bool collapse) {
				if (first < end && (collapse || !reparse))
					if (auto f = font(first, end)) f->SetHidden(collapse ? tomTrue : tomFalse);
			};
			for (const auto& line : lines)
			{
				const auto& grid = grids[line.grid];
				// The delimiter remains real text. Reveal it at the caret.
				if (line.ruleEnd && (reparse || line.ruleEnd == show || line.ruleEnd == activeRule))
					if (auto f = font(line.end + 1, line.ruleEnd + !line.lastRow))
					{
						const bool editing = line.ruleEnd == show;
						f->SetSize(editing ? static_cast<float>(points) : 2.0f);
						f->SetForeColor(editing ? ink : paper);
					}
				if (!grid.changed) continue;
				const long first = line.bars.front(), last = line.bars.back();
				const auto background = line.ruleEnd && grid.tinted ? heading : paper;
				if (auto f = font(first, last + 1))
				{
					if (reparse) f->SetName(face);
					else f->SetSpacing(0);
					if (line.ruleEnd)
					{
						f->SetBold(tomTrue);
						f->SetBackColor(background);
					}
				}
				if (line.indent || !reparse)
				{
					CComPtr<ITextPara> paragraph;
					const auto indent = static_cast<float>(line.indent) * step;
					if (SUCCEEDED(span->GetPara(&paragraph))) paragraph->SetIndents(-indent, indent, 0);
				}
				for (long at : line.bars)
					if (auto f = font(at, at + 1)) f->SetForeColor(background);
				// Don't force an extra display line just for the closing
				// pipe and the final padding space after a long value.
				if (grid.fluid())
					space((std::max)(last - 1, line.cells.back().end), last + 1, -step);
				for (size_t i = 0; i < line.cells.size(); ++i)
				{
					const long left = line.bars[i], right = line.bars[i + 1];
					const auto& cell = line.cells[i];
					const size_t gap = i < line.fixed ? grid.tracks[i] - cell.width : 0;
					// Even negative spacing costs one pixel per space in
					// RichEdit. Fold only excess Markdown padding, keeping
					// one real space on each side for editing empty cells.
					const auto pad = static_cast<size_t>((std::max)(0L, cell.first - left - 2) +
						(std::max)(0L, right - cell.end - 1));
					padding(left + 2, cell.first, pad > gap);
					padding(cell.end, right - 1, pad > gap);
					const float extra = static_cast<float>(gap >= pad ? gap - pad : gap) * step;
					if (!extra) continue;
					const auto align = grid.align[i];
					const auto before = align == Detail::Align::Right ? extra :
						align == Detail::Align::Center ? extra / 2 : 0;
					// Expand padding, never an individual UTF-16 surrogate.
					if (right - left < 3 || cell.end == right)
						space(left, left + 1, extra);
					else
					{
						if (before) space(left, left + 1, before);
						if (before < extra) space(right - 1, right, extra - before);
					}
				}
			}
			for (auto& grid : grids) grid.changed = false;
			activeRule = show;
		}

		void draw(HWND editor, HDC dc, COLORREF accent, COLORREF paper, COLORREF border) const
		{
			if (empty() || !dc) return;
			RECT bounds{}, client{};
			::GetClientRect(editor, &client);
			::SendMessageW(editor, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&bounds));
			const POINTL top{bounds.left, bounds.top};
			const auto visible = ::SendMessageW(editor, EM_CHARFROMPOS, 0, reinterpret_cast<LPARAM>(&top));
			const auto point = [editor](long offset) {
				POINTL p{};
				::SendMessageW(editor, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&p), offset);
				return p;
			};
			// A logical record may occupy many display lines. At EOF there is
			// no next paragraph: estimate only the very last display line.
			const auto bottomOf = [&](long at, long y) {
				const auto line = ::SendMessageW(editor, EM_EXLINEFROMCHAR, 0, at);
				const auto next = ::SendMessageW(editor, EM_LINEINDEX, line + 1, 0);
				if (next >= 0) return point(static_cast<long>(next)).y;
				if (line > 0)
				{
					const auto prev = ::SendMessageW(editor, EM_LINEINDEX, line - 1, 0);
					const auto height = y - point(static_cast<long>(prev)).y;
					if (height >= em && height <= 2 * em) return y + height;
				}
				return y + em + em / 2;
			};

			const int state = ::SaveDC(dc);
			if (!state) return;
			const long half = (std::max)(1L, static_cast<long>(em * Advance / 2));
			const long frameLeft = (std::max)(client.left, bounds.left - half);
			const long frameRight = (std::min)(client.right, bounds.right + half);
			::IntersectClipRect(dc, frameLeft, bounds.top, frameRight, bounds.bottom);
			::SelectObject(dc, ::GetStockObject(DC_PEN));
			::SetDCPenColor(dc, border);
			::SetDCBrushColor(dc, Header(paper, accent));
			const auto fill = [&](RECT rect) {
				::FillRect(dc, &rect, static_cast<HBRUSH>(::GetStockObject(DC_BRUSH)));
			};
			const auto stroke = [&](long x, long y, long endX, long endY) {
				::MoveToEx(dc, x, y, nullptr);
				::LineTo(dc, endX, endY);
			};

			size_t current = grids.size();
			std::vector<long> edges;
			long left{}, right{};
			auto row = std::lower_bound(lines.begin(), lines.end(), visible,
				[](const Line& line, LRESULT at) { return line.end < at; });
			for (; row != lines.end(); ++row)
			{
				const auto first = point(row->bars.front()), last = point(row->bars.back());
				if (first.y >= bounds.bottom) break;
				const auto& grid = grids[row->grid];
				if (row->grid != current)
				{
					current = row->grid;
					edges.clear();
					// Take common x coordinates from the row with the most
					// aligned columns, even when that row is off screen.
					const auto& ref = lines[grid.reference];
					const auto origin = point(ref.bars.front());
					left = origin.x;
					right = grid.fluid() || point(ref.bars.back()).y != origin.y ?
						frameRight : (std::max)(point(ref.bars.back() + 1).x, point(lines[grid.header].bars.back() + 1).x);
					for (size_t i = 1; i <= ref.fixed && i + 1 < ref.bars.size(); ++i)
					{
						const auto p = point(ref.bars[i]);
						if (p.y != origin.y || p.x + half >= right) break;
						edges.push_back(p.x + half);
					}
				}
				const bool wrapped = first.y != last.y;
				const bool bottomEdge = row->lastRow || row->ruleEnd == activeRule;
				const long next = row->ruleEnd && !bottomEdge ? row->ruleEnd + 1 : row->end + 1;
				const long bottom = next < textEnd ? point(next).y : bottomOf(row->bars.back(), last.y);
				if (bottom <= bounds.top || bottom <= first.y) continue;
				if (row->ruleEnd && grid.tinted && !wrapped)
				{
					if (!bottomEdge) fill({left, point(row->end + 1).y, right, bottom});
					const auto titleEnd = point(row->bars.back() + 1).x;
					if (titleEnd < right) fill({titleEnd, first.y, right, bottom});
				}
				stroke(left, first.y, right, first.y);
				if (row->ruleEnd && !grid.tinted)
				{
					::SetDCPenColor(dc, accent);
					stroke(left, bottom - 1, right, bottom - 1);
					::SetDCPenColor(dc, border);
				}
				else if (bottomEdge) stroke(left, bottom - 1, right, bottom - 1);
				stroke(left, first.y, left, bottom);
				stroke(right - 1, first.y, right - 1, bottom);
				for (size_t i = 1; i + 1 < row->bars.size(); ++i)
				{
					const long at = row->bars[i];
					const auto pos = point(at);
					if (pos.y >= bounds.bottom) break;
					if (i <= row->fixed && i <= edges.size() && pos.y == first.y &&
						(!wrapped || row->indent) && std::abs(pos.x + half - edges[i - 1]) <= half * 2)
					{
						stroke(edges[i - 1], first.y, edges[i - 1], bottom);
						continue;
					}
					// After the first oversized cell the next fields can
					// start anywhere. Mark only their own fragment.
					const long y = pos.y == last.y ? bottom : bottomOf(at, pos.y);
					const long gap = em / 5;
					if (y > bounds.top) stroke(pos.x + half, pos.y + gap, pos.x + half, y - gap);
				}
			}
			::RestoreDC(dc, state);
		}
	};
}
