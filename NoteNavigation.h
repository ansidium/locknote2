// LockNote 2 — logical line navigation and regional timestamps. GPL-2.0-or-later.
#pragma once

#include <limits>
#include "DialogStyle.h"
#include "LiveMarkdown.h"
#include "utils.h"

namespace LockNote
{
	struct NotePosition
	{
		long line{ 1 }, total{ 1 }, column{ 1 };
	};

	// TOM paragraph indices follow actual breaks, independent of wrapping and zoom.
	inline CComPtr<ITextRange> NoteRange(HWND editor, long start)
	{
		CComPtr<IUnknown> object;
		CComPtr<ITextRange> range;
		if (::SendMessageW(editor, EM_GETOLEINTERFACE, 0, reinterpret_cast<LPARAM>(&object)) && object)
		{
			CComQIPtr<ITextDocument> doc(object);
			if (doc) doc->Range(start, start, &range);
		}
		return range;
	}

	inline bool GetNotePosition(HWND editor, long caret, NotePosition& position)
	{
		const long end = EditorLength(editor);
		if (!end)
		{
			position = {};
			return true;
		}
		auto range = NoteRange(editor, caret);
		long line{}, total{}, start{}, delta{};
		if (!range || range->GetIndex(tomParagraph, &line) != S_OK ||
			FAILED(range->StartOf(tomParagraph, tomMove, &delta)) || FAILED(range->GetStart(&start)) ||
			FAILED(range->SetRange(end, end)) || range->GetIndex(tomParagraph, &total) != S_OK ||
			line < 1 || total < line || start > caret) return false;
		position = { line, total, caret - start + 1 };
		return true;
	}

	inline std::wstring LocalTimestamp()
	{
		SYSTEMTIME now{};
		::GetLocalTime(&now);
		const auto time = [&](wchar_t* out, int length) {
			return ::GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &now, nullptr, out, length);
		};
		const auto date = [&](wchar_t* out, int length) {
			return ::GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &now, nullptr, out, length, nullptr);
		};
		const int t = time(nullptr, 0), d = date(nullptr, 0);
		if (t <= 1 || d <= 1) return {};
		std::wstring stamp(static_cast<size_t>(t) + d, L'\0');
		if (time(stamp.data(), t) != t || date(stamp.data() + t, d) != d) return {};
		stamp[t - 1] = L' ';
		stamp.pop_back();
		return stamp;
	}

	class GoToLineDialog : public CDialogImpl<GoToLineDialog>
	{
	public:
		enum { IDD = IDD_GOTO_LINE };
		GoToLineDialog(NotePosition position, bool dark) : m_pos(position), m_dark(dark) {}
		long Line() const { return m_pos.line; }

		BEGIN_MSG_MAP(GoToLineDialog)
			MESSAGE_HANDLER(WM_INITDIALOG, OnInit)
			MESSAGE_HANDLER(WM_DPICHANGED, OnDpiChanged)
			MESSAGE_HANDLER(WM_PAINT, OnPaint)
			MESSAGE_HANDLER(WM_LBUTTONDOWN, OnFrameClick)
			MESSAGE_HANDLER(WM_CTLCOLORDLG, OnColor)
			MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColor)
			MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColor)
			MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
			COMMAND_HANDLER(IDC_GOTO_LINE, EN_SETFOCUS, OnEdit)
			COMMAND_HANDLER(IDC_GOTO_LINE, EN_KILLFOCUS, OnEdit)
			COMMAND_HANDLER(IDC_GOTO_LINE, EN_CHANGE, OnEdit)
			COMMAND_ID_HANDLER(IDOK, OnClose)
			COMMAND_ID_HANDLER(IDCANCEL, OnClose)
		END_MSG_MAP()

	private:
		NotePosition m_pos;
		const bool m_dark;
		DialogStyle m_style;
		RECT m_frame{};
		bool m_error{};

		LRESULT OnInit(UINT, WPARAM, LPARAM, BOOL&)
		{
			auto title = WSTR(IDS_NOTE_GOTO);
			if (title.ends_with(L'\u2026')) title.pop_back();
			SetWindowTextW(title.c_str());
			auto prompt = WSTR(IDS_GOTO_PROMPT);
			const auto token = prompt.find(L"%d");
			if (token != std::wstring::npos) prompt.replace(token, 2, std::to_wstring(m_pos.total));
			SetDlgItemText(IDC_GOTO_PROMPT, prompt.c_str());
			SetDlgItemText(IDOK, WSTR(IDS_GOTO_ACTION).c_str());
			SetDlgItemText(IDCANCEL, WSTR(IDS_CANCEL).c_str());
			DialogStyle::PrepareButton(GetDlgItem(IDOK));
			DialogStyle::PrepareButton(GetDlgItem(IDCANCEL));
			auto edit = GetDlgItem(IDC_GOTO_LINE);
			edit.ModifyStyleEx(WS_EX_CLIENTEDGE | WS_EX_STATICEDGE, 0, SWP_FRAMECHANGED);
			SetDlgItemInt(IDC_GOTO_LINE, m_pos.line, FALSE);
			m_style.Initialize(*this, m_dark);
			Layout();
			CenterWindow(GetParent());
			edit.SetFocus();
			edit.SendMessage(EM_SETSEL, 0, -1);
			return FALSE;
		}

		void Layout(const RECT* suggested = nullptr)
		{
			const auto px = [this](int value) { return m_style.Px(value); };
			const int gap = px(8), margin = px(20);
			const auto error = DialogStyle::Measure(*this, m_style.body, WSTR(IDS_GOTO_ERROR));
			const int width = (std::max)(px(320), static_cast<int>(error.cx) + px(4));
			const int line = DialogStyle::Measure(*this, m_style.body, WSTR(IDS_GOTO_PROMPT)).cy;
			DialogStyle::Place(GetDlgItem(IDC_GOTO_PROMPT), margin, margin, width, line);
			const int y = margin + line + gap;
			m_frame = { margin, y, margin + width, y + px(38) };
			DialogStyle::Place(GetDlgItem(IDC_GOTO_LINE), margin + px(11), y + (px(38) - line) / 2, width - px(22), line);
			SendDlgItemMessage(IDC_GOTO_LINE, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
			DialogStyle::Place(GetDlgItem(IDC_GOTO_ERROR), margin, m_frame.bottom + px(5), width, error.cy);
			const int actions = m_frame.bottom + error.cy + px(12), button = (width - gap) / 2;
			DialogStyle::Place(GetDlgItem(IDOK), margin, actions, button, px(36));
			DialogStyle::Place(GetDlgItem(IDCANCEL), margin + width - button, actions, button, px(36));
			DialogStyle::Resize(*this, width + 2 * margin, actions + px(36) + margin, suggested);
		}

		LRESULT OnDpiChanged(UINT, WPARAM wParam, LPARAM lParam, BOOL&)
		{
			m_style.SetDpi(*this, HIWORD(wParam));
			Layout(reinterpret_cast<const RECT*>(lParam));
			Invalidate();
			return TRUE;
		}

		LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&)
		{
			CPaintDC dc(*this);
			RECT client{};
			GetClientRect(&client);
			::FillRect(dc, &client, m_style.background);
			DialogStyle::DrawField(dc, m_frame, m_style.input, m_style.border,
				m_error ? m_style.error : m_style.accent, m_style.surface,
				m_error || ::GetFocus() == GetDlgItem(IDC_GOTO_LINE), m_style.dpi);
			return 0;
		}

		LRESULT OnColor(UINT message, WPARAM wParam, LPARAM lParam, BOOL&)
		{
			const auto dc = reinterpret_cast<HDC>(wParam);
			const bool field = message == WM_CTLCOLOREDIT;
			const bool error = reinterpret_cast<HWND>(lParam) == GetDlgItem(IDC_GOTO_ERROR);
			::SetTextColor(dc, error ? m_style.error : m_style.foreground);
			::SetBkColor(dc, field ? m_style.input : m_style.surface);
			return reinterpret_cast<LRESULT>(field ? m_style.field.m_hBrush : m_style.background.m_hBrush);
		}

		LRESULT OnDrawItem(UINT, WPARAM, LPARAM lParam, BOOL&)
		{
			m_style.DrawButton(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
			return TRUE;
		}

		LRESULT OnFrameClick(UINT, WPARAM, LPARAM point, BOOL&)
		{
			if (::PtInRect(&m_frame, { GET_X_LPARAM(point), GET_Y_LPARAM(point) }))
				GetDlgItem(IDC_GOTO_LINE).SetFocus();
			return 0;
		}

		LRESULT OnEdit(WORD code, WORD, HWND, BOOL&)
		{
			if (code == EN_CHANGE && m_error)
			{
				m_error = false;
				SetDlgItemText(IDC_GOTO_ERROR, L"");
			}
			InvalidateRect(&m_frame, FALSE);
			return 0;
		}

		LRESULT OnClose(WORD, WORD id, HWND, BOOL&)
		{
			if (id == IDOK)
			{
				// ES_NUMBER alone does not validate pasted text.
				auto edit = GetDlgItem(IDC_GOTO_LINE);
				wchar_t input[std::numeric_limits<int>::digits10 + 2]{};
				int value{};
				if (edit.GetWindowTextLength() >= static_cast<int>(std::size(input)) ||
					!edit.GetWindowText(input, static_cast<int>(std::size(input))) ||
					!Utils::TryParseInt(wchar_to_utf8(input), value) || value < 1 || value > m_pos.total)
				{
					m_error = true;
					SetDlgItemText(IDC_GOTO_ERROR, WSTR(IDS_GOTO_ERROR).c_str());
					edit.SetFocus();
					edit.SendMessage(EM_SETSEL, 0, -1);
					InvalidateRect(&m_frame, FALSE);
					return 0;
				}
				m_pos.line = value;
			}
			EndDialog(id);
			return 0;
		}
	};
}
