// LockNote 2 — inline Markdown on the original UTF-16 text. GPL-2.0-or-later.
#pragma once

#include <richedit.h>
#include <tom.h>
#include "MarkdownRanges.h"
#include "MarkdownTableView.h"

namespace LockNote
{
	// RichEdit counts each paragraph break as one character. Keep the same
	// coordinate system for the parser, selections, formatting and search.
	inline int EditorLength(HWND editor, bool crlf = false)
	{
		GETTEXTLENGTHEX query{ GTL_NUMCHARS | GTL_PRECISE | (crlf ? GTL_USECRLF : 0u), 1200 };
		return static_cast<int>(::SendMessageW(editor, EM_GETTEXTLENGTHEX, reinterpret_cast<WPARAM>(&query), 0));
	}

	inline std::wstring EditorText(HWND editor, bool crlf = false)
	{
		std::wstring text(static_cast<size_t>(EditorLength(editor, crlf)) + 1, L'\0');
		GETTEXTEX query{ static_cast<DWORD>(text.size() * sizeof(wchar_t)), static_cast<DWORD>(crlf ? GT_USECRLF : GT_DEFAULT),
			1200, nullptr, nullptr };
		// Do not use GT_NOHIDDENTEXT. The punctuation is part of the note.
		const auto copied = ::SendMessageW(editor, EM_GETTEXTEX, reinterpret_cast<WPARAM>(&query),
			reinterpret_cast<LPARAM>(text.data()));
		text.resize(static_cast<size_t>(copied));
		return text;
	}

	// Explicit SF_TEXT prevents a note beginning with an RTF signature from
	// being parsed as formatting or embedded objects.
	inline bool LoadEditorText(HWND editor, std::wstring_view rest, bool selection = false)
	{
		EDITSTREAM stream{};
		stream.dwCookie = reinterpret_cast<DWORD_PTR>(&rest);
		stream.pfnCallback = [](DWORD_PTR cookie, LPBYTE buffer, LONG bytes, LONG* read) -> DWORD
		{
			auto& input = *reinterpret_cast<std::wstring_view*>(cookie);
			const size_t chars = (std::min)(input.size(), static_cast<size_t>(bytes) / sizeof(wchar_t));
			*read = static_cast<LONG>(chars * sizeof(wchar_t));
			memcpy(buffer, input.data(), *read);
			input.remove_prefix(chars);
			return 0;
		};
		::SendMessageW(editor, EM_STREAMIN, SF_TEXT | SF_UNICODE | (selection ? SFF_SELECTION : 0),
			reinterpret_cast<LPARAM>(&stream));
		return !stream.dwError && rest.empty();
	}

	class LiveMarkdown
	{
		using Kind = Markdown::Kind;
		std::vector<Markdown::Range> ranges;
		std::vector<int> lines;
		std::vector<int> emoji;
		MarkdownTable::View tables;
		CHARRANGE active{ -1, -1 };

		CHARRANGE activeLines(CHARRANGE selection) const
		{
			auto start = std::upper_bound(lines.begin(), lines.end(), selection.cpMin);
			auto end = std::upper_bound(lines.begin(), lines.end(), selection.cpMax);
			return { start == lines.begin() ? 0 : start[-1], end == lines.end() ? LONG_MAX : *end };
		}

		static bool visible(const Markdown::Range& r, CHARRANGE area)
		{
			return r.start < area.cpMax && r.end > area.cpMin;
		}

	public:
		bool hasTables() const { return !tables.empty(); }

		void drawTables(HWND editor, HDC dc, COLORREF accent, COLORREF paper, COLORREF border) const
		{
			tables.draw(editor, dc, accent, paper, border);
		}

		// TOM ranges never move the user's selection or reverse a Shift+Arrow
		// selection. A caret move changes just the affected punctuation.
		void update(HWND editor, HFONT font, int points, COLORREF ink, COLORREF paper,
			COLORREF accent, bool dark, bool reparse, bool restyle, bool wrap = true)
		{
			if (!editor || !font || (!reparse && ranges.empty() && tables.empty())) return;
			const bool hadTables = !tables.empty();
			if (reparse)
			{
				const bool wasStyled = !ranges.empty() || !emoji.empty() || !tables.empty();
				ranges.clear();
				lines.clear();
				emoji.clear();
				tables.clear();
				if (static_cast<size_t>(EditorLength(editor)) <= Markdown::MaxChars)
				{
					auto source = EditorText(editor);
					Markdown::Parse(source, ranges);
					tables.parse(source);
					for (size_t i = 0; i < source.size(); ++i)
					{
						if (!ranges.empty() && source[i] == L'\r') lines.push_back(static_cast<int>(i + 1));
						if (i + 1 < source.size() && source[i] >= 0xD83C && source[i] <= 0xD83E &&
							IS_LOW_SURROGATE(source[i + 1]) && emoji.size() + ranges.size() < Markdown::MaxRanges)
							emoji.push_back(static_cast<int>(i));
					}
					CryptoPP::SecureWipeBuffer(source.data(), source.size());
				}
				if (!restyle && !wasStyled && ranges.empty() && emoji.empty() && tables.empty()) return;
			}
			CHARRANGE selection{};
			::SendMessageW(editor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
			const auto show = activeLines(selection);
			const bool reflow = tables.layout(editor, font, wrap, selection, reparse);
			if (!reparse && show.cpMin == active.cpMin && show.cpMax == active.cpMax && !reflow) return;

			CComPtr<IUnknown> object;
			if (!::SendMessageW(editor, EM_GETOLEINTERFACE, 0, reinterpret_cast<LPARAM>(&object)) || !object) return;
			CComQIPtr<ITextDocument> doc(object);
			CComPtr<ITextRange> span;
			if (!doc || FAILED(doc->Range(0, 0, &span))) return;

			const auto modified = ::SendMessageW(editor, EM_GETMODIFY, 0, 0);
			const auto events = ::SendMessageW(editor, EM_SETEVENTMASK, 0, 0);
			long frozen{};
			doc->Freeze(&frozen);
			if (reparse)
			{
				CComPtr<ITextPara> paragraph;
				if (SUCCEEDED(span->SetRange(0, EditorLength(editor))) && SUCCEEDED(span->GetPara(&paragraph)))
				{
					if (hadTables) paragraph->SetIndents(0, 0, 0);
					paragraph->SetLineSpacing(tomLineSpaceMultiple, 1.15f);
				}

				LOGFONTW face{};
				::GetObjectW(font, sizeof(face), &face);
				CHARFORMAT2W base{};
				base.cbSize = sizeof(base);
				base.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR | CFM_BACKCOLOR | CFM_BOLD | CFM_SPACING |
					CFM_ITALIC | CFM_UNDERLINE | CFM_STRIKEOUT | CFM_HIDDEN;
				base.dwEffects = CFE_AUTOBACKCOLOR;
				base.crTextColor = ink;
				base.yHeight = points * 20;
				wcscpy_s(base.szFaceName, face.lfFaceName);
				::SendMessageW(editor, EM_SETCHARFORMAT, SCF_DEFAULT, reinterpret_cast<LPARAM>(&base));
				::SendMessageW(editor, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&base));
			}

			const COLORREF muted = DialogStyle::BlendColors(ink, paper, 76);
			for (const auto& r : ranges)
			{
				if (!reparse && (r.kind != Kind::Marker || visible(r, active) == visible(r, show))) continue;
				CComPtr<ITextFont> style;
				if (FAILED(span->SetRange(r.start, r.end)) || FAILED(span->GetFont(&style))) continue;
				switch (r.kind)
				{
				case Kind::Heading:
					style->SetName(CComBSTR(L"Segoe UI"));
					style->SetBold(tomTrue);
					style->SetSize(points * (r.level == 1 ? 1.65f : r.level == 2 ? 1.35f : 1.15f));
					break;
				case Kind::Bold: style->SetBold(tomTrue); break;
				case Kind::Italic: style->SetItalic(tomTrue); break;
				case Kind::Strike: style->SetStrikeThrough(tomTrue); break;
				case Kind::Highlight:
					style->SetBackColor(dark ? RGB(101, 79, 19) : RGB(255, 236, 160));
					break;
				case Kind::Code: case Kind::CodeBlock:
					style->SetName(CComBSTR(L"Consolas"));
					style->SetBackColor(DialogStyle::BlendColors(paper, ink, 24));
					break;
				case Kind::Quote:
					style->SetItalic(tomTrue);
					style->SetForeColor(muted);
					break;
				case Kind::List: case Kind::Task: case Kind::CheckedTask:
					style->SetBold(tomTrue);
					style->SetForeColor(accent);
					break;
				case Kind::Link: case Kind::WikiLink:
					style->SetForeColor(accent);
					style->SetUnderline(tomSingle);
					break;
				case Kind::Marker:
					style->SetForeColor(muted);
					style->SetHidden(visible(r, show) ? tomFalse : tomTrue);
					break;
				}
			}
			tables.style(span, points, ink, paper, accent, selection, reparse);
			if (reparse && !emoji.empty())
			{
				CComBSTR face(L"Segoe UI Emoji");
				for (int pos : emoji)
				{
					CComPtr<ITextFont> style;
					if (SUCCEEDED(span->SetRange(pos, pos + 2)) && SUCCEEDED(span->GetFont(&style)))
						style->SetName(face);
				}
			}
			active = show;
			::SendMessageW(editor, EM_SETMODIFY, modified, 0);
			doc->Unfreeze(&frozen);
			// A newly visible prefix changes the caret's screen position. RichEdit
			// keeps the correct offset but can leave the caret at the old x coordinate.
			if (selection.cpMin == selection.cpMax && ::GetFocus() == editor)
				::SendMessageW(editor, EM_SETSEL, selection.cpMin, selection.cpMax);
			::SendMessageW(editor, EM_SETEVENTMASK, 0, events);
		}
	};
}
