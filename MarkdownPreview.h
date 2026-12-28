#pragma once

#include <md4c.h>
#include <richedit.h>
#include "utf8unicode.h"

// The control receives plain UTF-16 plus character ranges. No markup is
// passed to a browser, URL handler, RTF reader or object loader.
class MarkdownPreview
{
	struct Style
	{
		DWORD effects{};
		unsigned heading{};
		bool code{}, accent{}, mark{}, symbol{}, emoji{};
		bool operator==(const Style&) const = default;
	};
	struct Run { LONG first, last; Style style; };
	struct Document
	{
		// Cap the extra allocations and formatting messages for complex input.
		static constexpr size_t maxChars = 1024 * 1024;
		static constexpr size_t maxRuns = 8192;
		std::wstring text;
		std::vector<Run> runs;
		std::vector<Style> stack;
		std::vector<unsigned> lists;
		Style style;
		bool firstCell{};

		~Document() { CryptoPP::SecureWipeBuffer(text.data(), text.size()); }

		void append(std::wstring_view part)
		{
			if (part.empty()) return;
			const LONG start = static_cast<LONG>(text.size());
			text.append(part);
			if (style == Style{}) return;
			if (!runs.empty() && runs.back().last == start && runs.back().style == style)
				runs.back().last = static_cast<LONG>(text.size());
			else
				runs.push_back({start, static_cast<LONG>(text.size()), style});
		}

		void line(bool space = false)
		{
			if (text.empty()) return;
			if (text.back() != L'\r') text += L'\r';
			if (space && !text.ends_with(L"\r\r")) text += L'\r';
		}

		int check() const
		{
			return text.size() > maxChars || runs.size() > maxRuns || stack.size() > 128;
		}

		static int enter(MD_BLOCKTYPE type, void* detail, void* context)
		{
			auto& d = *static_cast<Document*>(context);
			d.stack.push_back(d.style);
			switch (type)
			{
			case MD_BLOCK_H:
				d.line(true);
				d.style.effects |= CFE_BOLD;
				d.style.heading = static_cast<MD_BLOCK_H_DETAIL*>(detail)->level;
				break;
			case MD_BLOCK_HR: d.line(); d.append(L"──────────────"); break;
			case MD_BLOCK_QUOTE:
				d.line(); d.style.accent = true; d.append(L"▎ "); break;
			case MD_BLOCK_CODE: d.line(); d.style.code = true; break;
			case MD_BLOCK_OL: d.lists.push_back(static_cast<MD_BLOCK_OL_DETAIL*>(detail)->start); break;
			case MD_BLOCK_UL: d.lists.push_back(0); break;
			case MD_BLOCK_LI:
			{
				d.line();
				const auto& li = *static_cast<MD_BLOCK_LI_DETAIL*>(detail);
				if (!d.lists.empty())
				{
					d.text.append((d.lists.size() - 1) * 3, L' ');
					if (li.is_task)
					{
						d.style.symbol = true;
						d.append(li.task_mark == ' ' ? L"☐" : L"☑");
						d.style.symbol = false;
						d.append(L"  ");
					}
					else if (d.lists.back()) d.append(std::to_wstring(d.lists.back()++) + L".  ");
					else d.append(L"•  ");
				}
				break;
			}
			case MD_BLOCK_TR: d.line(); d.firstCell = true; break;
			case MD_BLOCK_TH:
				d.style.effects |= CFE_BOLD;
				[[fallthrough]];
			case MD_BLOCK_TD:
				if (!d.firstCell) d.append(L"\t");
				d.firstCell = false;
				break;
			default: break;
			}
			return d.check();
		}

		static int leave(MD_BLOCKTYPE type, void*, void* context)
		{
			auto& d = *static_cast<Document*>(context);
			d.style = d.stack.back();
			d.stack.pop_back();
			switch (type)
			{
			case MD_BLOCK_UL: case MD_BLOCK_OL: d.lists.pop_back(); d.line(); break;
			case MD_BLOCK_P: d.line(); break;
			case MD_BLOCK_LI: case MD_BLOCK_H: case MD_BLOCK_HR: case MD_BLOCK_CODE:
			case MD_BLOCK_TR: case MD_BLOCK_QUOTE: d.line(); break;
			default: break;
			}
			return d.check();
		}

		static int span(MD_SPANTYPE type, void*, void* context)
		{
			auto& d = *static_cast<Document*>(context);
			d.stack.push_back(d.style);
			switch (type)
			{
			case MD_SPAN_EM: d.style.effects |= CFE_ITALIC; break;
			case MD_SPAN_STRONG: d.style.effects |= CFE_BOLD; break;
			case MD_SPAN_DEL: d.style.effects |= CFE_STRIKEOUT; break;
			case MD_SPAN_A: case MD_SPAN_WIKILINK:
				d.style.accent = true; d.style.effects |= CFE_UNDERLINE; break;
			case MD_SPAN_CODE: d.style.code = true; break;
			case MD_SPAN_MARK: d.style.mark = true; break;
			default: break;
			}
			return d.check();
		}

		static int endSpan(MD_SPANTYPE, void*, void* context)
		{
			auto& d = *static_cast<Document*>(context);
			d.style = d.stack.back();
			d.stack.pop_back();
			return 0;
		}

		static int content(MD_TEXTTYPE kind, const char* data, MD_SIZE size, void* context)
		{
			auto& d = *static_cast<Document*>(context);
			if (kind == MD_TEXT_BR || kind == MD_TEXT_SOFTBR)
				d.text += L'\r';
			else
			{
				auto part = utf8_to_wstring({data, size});
				std::replace(part.begin(), part.end(), L'\n', L'\r');
				// Supplementary emoji may have no glyph in the body font.
				std::wstring_view rest(part);
				while (true)
				{
					const size_t i = rest.find_first_of(L"\xD83C\xD83D\xD83E");
					if (i == std::wstring_view::npos || i + 1 >= rest.size()) break;
					d.append(rest.substr(0, i));
					d.style.emoji = true;
					d.append(rest.substr(i, 2));
					d.style.emoji = false;
					rest.remove_prefix(i + 2);
					if (d.check()) return 1;
				}
				d.append(rest);
			}
			return d.check();
		}

		bool parse(std::string_view source)
		{
			MD_PARSER parser{};
			parser.flags = MD_FLAG_NOHTML | MD_FLAG_TABLES | MD_FLAG_STRIKETHROUGH |
				MD_FLAG_TASKLISTS | MD_FLAG_WIKILINKS | MD_FLAG_HIGHLIGHT;
			parser.enter_block = enter;
			parser.leave_block = leave;
			parser.enter_span = span;
			parser.leave_span = endSpan;
			parser.text = content;
			return source.size() <= maxChars &&
				md_parse(source.data(), static_cast<MD_SIZE>(source.size()), &parser, this) == 0;
		}
	};

	HWND window{};
	HMODULE library{};

public:
	static constexpr int controlId = IDC_MARKDOWN_PREVIEW;
	~MarkdownPreview() { if (library) ::FreeLibrary(library); }
	HWND handle() const { return window; }

	void close()
	{
		if (window) ::DestroyWindow(window);
		window = nullptr;
	}

	bool render(HWND owner, std::string_view source, COLORREF ink, COLORREF paper,
		COLORREF accent, int points, bool dark)
	{
		Document document;
		if (!document.parse(source)) return false;
		if (!library) library = ::LoadLibraryExW(L"Msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
		if (!library) return false;
		if (!window)
			window = ::CreateWindowExW(0, MSFTEDIT_CLASS, L"",
				WS_CHILD | WS_CLIPSIBLINGS | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_NOOLEDRAGDROP,
				0, 0, 0, 0, owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(controlId)),
				::GetModuleHandleW(nullptr), nullptr);
		if (!window) return false;
		auto send = [&](UINT msg, WPARAM w = 0, LPARAM l = 0) { return ::SendMessageW(window, msg, w, l); };
		const auto scroll = send(EM_GETFIRSTVISIBLELINE);
		send(WM_SETREDRAW, FALSE);
		send(EM_SETBKGNDCOLOR, 0, paper);
		send(EM_SETUNDOLIMIT, 0);
		send(EM_EXLIMITTEXT, 0, Document::maxChars);
		if (!::SetWindowTextW(window, document.text.c_str()))
			return false;
		auto format = [&](const Style& style, WPARAM which)
		{
			CHARFORMAT2W f{};
			f.cbSize = sizeof(f);
			f.dwMask = CFM_FACE | CFM_COLOR | CFM_SIZE | CFM_BOLD | CFM_ITALIC |
				CFM_STRIKEOUT | CFM_UNDERLINE | CFM_BACKCOLOR;
			f.dwEffects = style.emoji || style.symbol ? 0 : style.effects;
			f.yHeight = points * 20;
			if (style.heading)
				f.yHeight += points * (style.heading == 1 ? 14 : std::max(1, 10 - 2 * static_cast<int>(style.heading)));
			f.crTextColor = style.accent ? accent : ink;
			f.crBackColor = style.mark ? (dark ? RGB(99, 78, 27) : RGB(255, 237, 164)) :
				style.code ? (dark ? RGB(47, 54, 65) : RGB(230, 237, 244)) : paper;
			wcscpy_s(f.szFaceName, style.emoji ? L"Segoe UI Emoji" : style.symbol ? L"Segoe UI Symbol" :
				style.code ? L"Consolas" : L"Segoe UI");
			send(EM_SETCHARFORMAT, which, reinterpret_cast<LPARAM>(&f));
		};
		format({}, SCF_ALL);
		// 1.1 lines plus a small gap. Headings have an extra break above them.
		PARAFORMAT2 paragraph{};
		paragraph.cbSize = sizeof(paragraph);
		paragraph.dwMask = PFM_SPACEAFTER | PFM_LINESPACING;
		paragraph.dySpaceAfter = points * 5;
		paragraph.bLineSpacingRule = 5;
		paragraph.dyLineSpacing = 22;
		send(EM_SETSEL, 0, -1);
		send(EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&paragraph));
		for (const auto& run : document.runs)
		{
			send(EM_SETSEL, run.first, run.last);
			format(run.style, SCF_SELECTION);
		}
		send(EM_SETSEL);
		send(EM_LINESCROLL, 0, scroll - send(EM_GETFIRSTVISIBLELINE));
		send(WM_SETREDRAW, TRUE);
		::InvalidateRect(window, nullptr, TRUE);
		return true;
	}
};
