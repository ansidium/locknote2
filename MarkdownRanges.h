// LockNote 2 — source-preserving Markdown formatting. GPL-2.0-or-later.
#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <vector>
#include <md4c.h>
#include "utf8unicode.h"

namespace LockNote::Markdown
{
	enum class Kind
	{
		Heading, Bold, Italic, Strike, Highlight, Code, CodeBlock,
		Quote, List, Task, CheckedTask, Link, WikiLink, Marker
	};

	// Half-open UTF-16 offsets into the original EDIT buffer. Styles may overlap.
	struct Range
	{
		int start, end;
		Kind kind;
		int level{};
	};

	inline constexpr size_t MaxChars = 1024 * 1024;
	inline constexpr size_t MaxRanges = 8192;

	namespace Detail
	{
		// Nested spans pass both their visible content and the full source extent
		// to their parent, so ***text*** gets both styles on the same four letters.
		struct Extent
		{
			int start{-1}, end{}, left{-1}, right{};

			void include(const Extent& child)
			{
				if (child.start < 0) return;
				if (start < 0) *this = child;
				end = child.end;
				right = child.right;
			}
		};

		struct Parser
		{
			std::wstring_view source;
			std::vector<Range>& ranges;
			std::string utf8;
			std::vector<Extent> stack;
			size_t byte{};
			int unit{};
			// Destinations and wiki targets occupy disjoint source regions. Cap
			// all delimiter scans together, even on ambiguous reference syntax.
			size_t linkBudget{source.size()};

			~Parser() { SecureZeroMemory(utf8.data(), utf8.size()); }

			int size() const { return static_cast<int>(source.size()); }

			void add(Kind kind, int start, int end, int level = 0)
			{
				if (start >= 0 && start < end && end <= size() && ranges.size() <= MaxRanges)
					ranges.push_back({start, end, kind, level});
			}

			// MD4C emits source-backed text in order. Count UTF-8 leading bytes
			// once, accounting for the two UTF-16 units of supplementary scalars.
			int offset(size_t target)
			{
				while (byte < target)
				{
					const auto c = static_cast<unsigned char>(utf8[byte++]);
					if ((c & 0xC0) != 0x80) unit += c >= 0xF0 ? 2 : 1;
				}
				return unit;
			}

			static int text(MD_TEXTTYPE, const char* data, MD_SIZE count, void* context)
			{
				auto& p = *static_cast<Parser*>(context);
				// Soft breaks and synthesized code indentation have no source address.
				const auto pos = reinterpret_cast<std::uintptr_t>(data) -
					reinterpret_cast<std::uintptr_t>(p.utf8.data());
				if (!count || pos < p.byte || pos >= p.utf8.size() || count > p.utf8.size() - pos)
					return 0;
				const int start = p.offset(pos);
				const int end = p.offset(pos + count);
				p.stack.back().include({start, end, start, end});
				return 0;
			}

			int push()
			{
				if (stack.size() >= 128) return 1;
				stack.emplace_back();
				return 0;
			}

			int pop()
			{
				const auto child = stack.back();
				stack.pop_back();
				if (!stack.empty()) stack.back().include(child);
				return ranges.size() > MaxRanges;
			}

			void markers(Extent& e, int left, int right)
			{
				add(Kind::Marker, left, e.left);
				add(Kind::Marker, e.right, right);
				e.left = left;
				e.right = right;
			}

			void pair(Extent& e, std::wstring_view allowed, int width)
			{
				if (e.left < width || e.right + width > size()) return;
				const wchar_t ch = source[e.left - 1];
				if (allowed.find(ch) == std::wstring_view::npos) return;
				for (int i = 0; i < width; ++i)
					if (source[e.left - i - 1] != ch || source[e.right + i] != ch) return;
				markers(e, e.left - width, e.right + width);
			}

			void codeSpan(Extent& e)
			{
				add(Kind::Code, e.start, e.end);
				int left = e.left, right = e.right;
				// MD4C consumes one padding space on either side of literal backticks.
				if (left && right < size() && source[left - 1] == L' ' && source[right] == L' ')
				{
					--left;
					++right;
				}
				int ticks = 0;
				while (left && source[left - 1] == L'`')
				{
					--left;
					++ticks;
				}
				if (!ticks) return;
				while (ticks-- > 0)
					if (right == size() || source[right++] != L'`') return;
				markers(e, left, right);
			}

			void link(Extent& e, MD_SPANTYPE type)
			{
				const int a = e.left, b = e.right;
				if (!a || b >= size()) return;
				if (type == MD_SPAN_WIKILINK)
				{
					int left = a;
					if (source[a - 1] == L'|')
					{
						--left;
						while (left > 0 && linkBudget && source[left - 1] != L'[' &&
							source[left - 1] != L'\r' && source[left - 1] != L'\n')
						{
							--linkBudget;
							--left;
						}
					}
					if (left >= 2 && source.substr(left - 2, 2) == L"[[" && source.substr(b, 2) == L"]]")
						markers(e, left - 2, b + 2);
					return;
				}
				if (type == MD_SPAN_A && source[a - 1] == L'<' && source[b] == L'>')
				{
					markers(e, a - 1, b + 1);
					return;
				}
				if (source[a - 1] != L'[' || source.substr(b, 2) != L"](") return;
				const int left = a - (type == MD_SPAN_IMG ? 2 : 1);
				if (type == MD_SPAN_IMG && (left < 0 || source[left] != L'!')) return;
				// Keep ambiguous destinations visible. Never open or resolve a URL.
				int depth = 1;
				for (int i = b + 2; i < size() && linkBudget; ++i)
				{
					--linkBudget;
					const wchar_t ch = source[i];
					if (ch == L'\r' || ch == L'\n' || ch == L'"' || ch == L'<' || ch == L'\'') return;
					if (ch == L'\\') { ++i; continue; }
					if (ch == L'(') ++depth;
					if (ch == L')' && --depth == 0)
					{
						markers(e, left, i + 1);
						return;
					}
				}
			}

			static int enterSpan(MD_SPANTYPE, void*, void* context)
			{
				return static_cast<Parser*>(context)->push();
			}

			static int leaveSpan(MD_SPANTYPE type, void*, void* context)
			{
				auto& p = *static_cast<Parser*>(context);
				auto& e = p.stack.back();
				if (e.start < 0) return p.pop();
				switch (type)
				{
				case MD_SPAN_STRONG:
					p.add(Kind::Bold, e.start, e.end);
					p.pair(e, L"*_", 2);
					break;
				case MD_SPAN_EM:
					p.add(Kind::Italic, e.start, e.end);
					p.pair(e, L"*_", 1);
					break;
				case MD_SPAN_DEL:
					p.add(Kind::Strike, e.start, e.end);
					p.pair(e, L"~", e.left >= 2 && p.source[e.left - 2] == L'~' ? 2 : 1);
					break;
				case MD_SPAN_MARK:
					p.add(Kind::Highlight, e.start, e.end);
					p.pair(e, L"=", 2);
					break;
				case MD_SPAN_CODE:
					p.codeSpan(e);
					break;
				case MD_SPAN_A: case MD_SPAN_IMG: case MD_SPAN_WIKILINK:
					p.add(type == MD_SPAN_WIKILINK ? Kind::WikiLink : Kind::Link, e.start, e.end);
					p.link(e, type);
					break;
				default: break;
				}
				return p.pop();
			}

			int skipSpaceBack(int i) const
			{
				while (i && (source[i - 1] == L' ' || source[i - 1] == L'\t')) --i;
				return i;
			}

			int lineStart(int i) const
			{
				while (i && source[i - 1] != L'\r' && source[i - 1] != L'\n') --i;
				return i;
			}

			int lineEnd(int i) const
			{
				while (i < size() && source[i] != L'\r' && source[i] != L'\n') ++i;
				return i;
			}

			void heading(Extent& e, int level)
			{
				add(Kind::Heading, e.start, e.end, level);
				int i = skipSpaceBack(e.left);
				const int after = i;
				while (i && source[i - 1] == L'#') --i;
				if (after - i != level) return; // A setext heading has no ATX prefix.
				int j = e.right;
				while (j < size() && (source[j] == L' ' || source[j] == L'\t')) ++j;
				const int before = j;
				while (j < size() && source[j] == L'#') ++j;
				markers(e, i, j > before ? j : e.right);
			}

			void item(Extent& e)
			{
				const int after = skipSpaceBack(e.left);
				if (!after || after == e.left) return;
				int start = after - 1;
				const wchar_t ch = source[start];
				if (ch == L'.' || ch == L')')
				{
					while (start && source[start - 1] >= L'0' && source[start - 1] <= L'9') --start;
					if (start == after - 1) return;
				}
				else if (ch != L'-' && ch != L'+' && ch != L'*') return;
				add(Kind::List, start, after);
				e.left = start;
			}

			void codeBlock(const Extent& e, wchar_t fence)
			{
				add(Kind::CodeBlock, e.start, e.end);
				if (!fence) return;
				const int first = lineStart(e.left);
				const int last = lineEnd(e.right);
				if (!first || last == size()) return;
				const int open = lineStart(first - 1);
				const int close = lineEnd(last + 1);
				int a = open, b = last + 1;
				while (a < first - 1 && source[a] == L' ') ++a;
				while (b < close && source[b] == L' ') ++b;
				const int start = a, stop = b;
				while (a < first - 1 && source[a] == fence) ++a;
				while (b < close && source[b] == fence) ++b;
				if (a - start >= 3 && b - stop >= a - start && skipSpaceBack(close) == b)
				{
					add(Kind::Marker, open, first - 1);
					add(Kind::Marker, last + 1, close);
				}
			}

			static int enterBlock(MD_BLOCKTYPE type, void* detail, void* context)
			{
				auto& p = *static_cast<Parser*>(context);
				if (p.push()) return 1;
				if (type == MD_BLOCK_LI)
				{
					const auto& li = *static_cast<MD_BLOCK_LI_DETAIL*>(detail);
					if (li.is_task && li.task_mark_offset >= p.byte && li.task_mark_offset < p.utf8.size())
					{
						const int at = p.offset(li.task_mark_offset);
						p.add(li.task_mark == ' ' ? Kind::Task : Kind::CheckedTask, at - 1, at + 2);
						p.stack.back().include({at - 1, at + 2, at - 1, at + 2});
					}
				}
				return 0;
			}

			static int leaveBlock(MD_BLOCKTYPE type, void* detail, void* context)
			{
				auto& p = *static_cast<Parser*>(context);
				auto& e = p.stack.back();
				if (e.start < 0) return p.pop();
				switch (type)
				{
				case MD_BLOCK_H:
					p.heading(e, static_cast<int>(static_cast<MD_BLOCK_H_DETAIL*>(detail)->level));
					break;
				case MD_BLOCK_QUOTE:
					p.add(Kind::Quote, e.start, e.end);
					break;
				case MD_BLOCK_LI:
					p.item(e);
					break;
				case MD_BLOCK_CODE:
					p.codeBlock(e, static_cast<MD_BLOCK_CODE_DETAIL*>(detail)->fence_char);
					break;
				default: break;
				}
				return p.pop();
			}
		};
	}

	// RichEdit reports a single CR per paragraph. Convert only the parser's
	// private copy to LF, keeping every offset in the source unchanged.
	inline bool Parse(std::wstring_view source, std::vector<Range>& ranges)
	{
		ranges.clear();
		if (source.empty()) return true;
		if (source.size() > MaxChars) return false;
		Detail::Parser p{source, ranges, LockNote::Text::ToUtf8(source, WC_ERR_INVALID_CHARS, MaxChars * 3), {}};
		if (p.utf8.empty()) return false;
		std::replace(p.utf8.begin(), p.utf8.end(), '\r', '\n');
		MD_PARSER parser{};
		parser.flags = MD_FLAG_NOHTML | MD_FLAG_TABLES | MD_FLAG_STRIKETHROUGH |
			MD_FLAG_TASKLISTS | MD_FLAG_WIKILINKS | MD_FLAG_HIGHLIGHT;
		parser.enter_block = Detail::Parser::enterBlock;
		parser.leave_block = Detail::Parser::leaveBlock;
		parser.enter_span = Detail::Parser::enterSpan;
		parser.leave_span = Detail::Parser::leaveSpan;
		parser.text = Detail::Parser::text;
		if (md_parse(p.utf8.data(), static_cast<MD_SIZE>(p.utf8.size()), &parser, &p) == 0)
			return true;
		ranges.clear();
		return false;
	}
}
