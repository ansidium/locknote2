// LockNote 2 — themed confirmations and notices. GPL-2.0-or-later.
#pragma once

#include "DialogStyle.h"
#include "utils.h"

namespace Utils
{
	class NoteMessage : public CDialogImpl<NoteMessage>
	{
	public:
		enum { IDD = IDD_NOTE_MESSAGE };

		NoteMessage(const std::wstring& text, UINT flags, bool dark)
			: m_text(text), m_flags(flags), m_dark(dark) {}

		BEGIN_MSG_MAP(NoteMessage)
			MESSAGE_HANDLER(WM_INITDIALOG, OnInit)
			MESSAGE_HANDLER(WM_DPICHANGED, OnDpiChanged)
			MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
			MESSAGE_HANDLER(WM_CTLCOLORDLG, OnColor)
			MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColor)
			MESSAGE_HANDLER(WM_PAINT, OnPaint)
			MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
			MESSAGE_HANDLER(WM_CLOSE, OnClose)
			COMMAND_RANGE_HANDLER(IDOK, IDNO, OnAction)
		END_MSG_MAP()

	private:
		DialogStyle m_style;
		const std::wstring& m_text;
		const UINT m_flags;
		const bool m_dark;
		std::array<UINT, 3> m_ids{};
		UINT m_count{};
		HICON m_icon{};

		LRESULT OnInit(UINT, WPARAM, LPARAM, BOOL&)
		{
			switch (m_flags & MB_TYPEMASK)
			{
			case MB_OK: m_ids = { IDOK }; break;
			case MB_OKCANCEL: m_ids = { IDOK, IDCANCEL }; break;
			case MB_YESNO:
				m_ids = { IDYES, IDNO };
				::EnableMenuItem(::GetSystemMenu(m_hWnd, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);
				break;
			case MB_YESNOCANCEL: m_ids = { IDYES, IDNO, IDCANCEL }; break;
			default: EndDialog(0); return FALSE;
			}
			SetWindowTextW(WSTR(IDR_MAINFRAME).c_str());
			if (!SetDlgItemText(IDC_NOTE_MESSAGE, m_text.c_str()))
			{
				EndDialog(0);
				return FALSE;
			}
			for (UINT id : m_ids)
			{
				if (!id) break;
				const auto label = WSTR(id == IDCANCEL ? IDS_CANCEL : id);
				if (label.empty() || !::CreateWindowExW(0, L"Button", label.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP,
					0, 0, 0, 0, m_hWnd, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), _Module.GetModuleInstance(), nullptr))
				{
					EndDialog(0);
					return FALSE;
				}
				++m_count;
			}
			const UINT index = (m_flags & MB_DEFMASK) >> 8;
			m_style.primaryButton = m_ids[index < m_count ? index : 0];
			SendMessage(DM_SETDEFID, m_style.primaryButton);
			for (UINT i = 0; i < m_count; ++i)
				DialogStyle::PrepareButton(GetDlgItem(m_ids[i]));

			m_style.Initialize(*this, m_dark);
			if (!Layout(nullptr))
			{
				EndDialog(0);
				return FALSE;
			}
			CenterWindow(GetParent());
			GetDlgItem(m_style.primaryButton).SetFocus();
			::MessageBeep(m_flags & MB_ICONMASK);
			return FALSE;
		}

		bool Layout(const RECT* suggested)
		{
			const auto px = [this](int value) { return m_style.Px(value); };
			const int gap = px(8), margin = px(20), size = px(32), button = px(100);
			const UINT icon = m_flags & MB_ICONMASK;
			const LPCWSTR name = icon == MB_ICONERROR ? IDI_ERROR : icon == MB_ICONWARNING ? IDI_WARNING : nullptr;
			m_icon = name ? static_cast<HICON>(::LoadImageW(nullptr, name, IMAGE_ICON, size, size, LR_SHARED)) : nullptr;
			const int indent = m_icon ? size + px(14) : 0;
			const int buttons = static_cast<int>(m_count) * (button + gap) - gap;
			const int minimum = (std::max)(buttons, px(292));
			const int natural = static_cast<int>(DialogStyle::Measure(*this, m_style.body, m_text).cx) + indent;
			MONITORINFO monitor{ sizeof(monitor) };
			::GetMonitorInfoW(::MonitorFromWindow(*this, MONITOR_DEFAULTTONEAREST), &monitor);
			const auto& work = monitor.rcWork;
			const int available = work.right - work.left - 2 * margin - px(16);
			if (available < minimum) return false;

			// SS_EDITCONTROL wraps even a single uninterrupted filename. Keep the original
			// string on the Static so screen readers and automation see the exact path.
			int width = std::clamp(natural, minimum, (std::min)(available, px(456)));
			int height = DialogStyle::TextHeight(*this, m_style.body, m_text, width - indent, DT_EDITCONTROL);
			const int limit = work.bottom - work.top - px(144);
			if (height > limit)
			{
				width = available;
				height = DialogStyle::TextHeight(*this, m_style.body, m_text, width - indent, DT_EDITCONTROL);
				if (height > limit) return false;
			}
			const int row = (std::max)(height, size);
			DialogStyle::Place(GetDlgItem(IDC_NOTE_MESSAGE), margin + indent, margin + (row - height) / 2,
				width - indent, height);
			const int y = margin + row + px(24);
			int x = margin + width - buttons;
			for (UINT i = 0; i < m_count; ++i, x += button + gap)
				DialogStyle::Place(GetDlgItem(m_ids[i]), x, y, button, px(36));
			DialogStyle::Resize(*this, width + 2 * margin, y + px(36) + margin, suggested);
			return true;
		}

		LRESULT OnDpiChanged(UINT, WPARAM wParam, LPARAM lParam, BOOL&)
		{
			m_style.SetDpi(*this, HIWORD(wParam));
			if (!Layout(reinterpret_cast<const RECT*>(lParam))) EndDialog(0);
			else Invalidate();
			return TRUE;
		}

		LRESULT OnActivate(UINT, WPARAM, LPARAM, BOOL& handled)
		{
			RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
			handled = FALSE;
			return 0;
		}

		LRESULT OnColor(UINT, WPARAM wParam, LPARAM, BOOL&)
		{
			const auto dc = reinterpret_cast<HDC>(wParam);
			::SetTextColor(dc, m_style.foreground);
			::SetBkColor(dc, m_style.surface);
			return reinterpret_cast<LRESULT>(m_style.background.m_hBrush);
		}

		LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&)
		{
			CPaintDC dc(*this);
			RECT client{};
			GetClientRect(&client);
			::FillRect(dc, &client, m_style.background);
			if (m_icon)
			{
				const int margin = m_style.Px(20), size = m_style.Px(32);
				::DrawIconEx(dc, margin, margin, m_icon, size, size, 0, nullptr, DI_NORMAL);
			}
			return 0;
		}

		LRESULT OnDrawItem(UINT, WPARAM, LPARAM lParam, BOOL&)
		{
			m_style.DrawButton(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
			return TRUE;
		}

		LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL& handled)
		{
			return OnAction(0, IDCANCEL, nullptr, handled);
		}

		LRESULT OnAction(WORD, WORD id, HWND, BOOL&)
		{
			if (id == IDCANCEL && (m_flags & MB_TYPEMASK) == MB_OK) id = IDOK;
			if (GetDlgItem(id)) EndDialog(id);
			return 0;
		}
	};

	inline int ShowNoteMessage(HWND owner, const std::wstring& text, UINT flags, bool dark)
	{
		NoteMessage dialog(text, flags, dark);
		const auto result = dialog.DoModal(owner);
		return result > 0 ? static_cast<int>(result) : ::MessageBoxW(owner, text.c_str(), WSTR(IDR_MAINFRAME).c_str(), flags);
	}
}
