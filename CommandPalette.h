// Native command picker for LockNote. GPL-2.0-or-later.
#pragma once

#include "DialogStyle.h"
#include "utils.h"

struct CommandPaletteItem
{
	UINT m_commandId{};
	std::wstring m_caption;
	std::wstring m_keywords;
};

class CCommandPaletteDlg : public CDialogImpl<CCommandPaletteDlg>
{
public:
	enum { IDD = IDD_COMMAND_PALETTE };

	std::vector<CommandPaletteItem> m_items;
	UINT m_selectedCommandId{};
	bool m_dark{};

	BEGIN_MSG_MAP(CCommandPaletteDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_DPICHANGED, OnDpiChanged)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnClick)
		MESSAGE_HANDLER(WM_CTLCOLORDLG, OnColor)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColor)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColor)
		MESSAGE_HANDLER(WM_CTLCOLORLISTBOX, OnColor)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		COMMAND_HANDLER(IDC_COMMAND_PALETTE_SEARCH, EN_CHANGE, OnSearchChanged)
		COMMAND_HANDLER(IDC_COMMAND_PALETTE_SEARCH, EN_SETFOCUS, OnFocus)
		COMMAND_HANDLER(IDC_COMMAND_PALETTE_SEARCH, EN_KILLFOCUS, OnFocus)
		COMMAND_HANDLER(IDC_COMMAND_PALETTE_LIST, LBN_DBLCLK, OnCloseCmd)
		COMMAND_ID_HANDLER(IDOK, OnCloseCmd)
		COMMAND_ID_HANDLER(IDCANCEL, OnCloseCmd)
	END_MSG_MAP()

private:
	DialogStyle m_style;
	CListBox m_list;
	CWindow m_empty;
	RECT m_searchFrame{};
	int m_hotRow{ LB_ERR };

	LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL&)
	{
		ModifyStyle(0, WS_CLIPCHILDREN);
		SetWindowTextW(WSTR(IDS_COMMAND_PALETTE_TITLE).c_str());
		SetDlgItemText(IDC_COMMAND_PALETTE_STATUS, WSTR(IDS_COMMAND_PALETTE_CUE).c_str());
		m_empty = ::CreateWindowExW(0, L"Static", WSTR(IDS_COMMAND_PALETTE_NO_RESULTS).c_str(),
			WS_CHILD | SS_CENTER | SS_CENTERIMAGE | SS_NOPREFIX, 0, 0, 0, 0, m_hWnd, nullptr,
			_Module.GetModuleInstance(), nullptr);
		SetDlgItemText(IDOK, WSTR(IDS_COMMAND_RUN).c_str());
		SetDlgItemText(IDCANCEL, WSTR(IDS_CANCEL).c_str());
		DialogStyle::PrepareButton(GetDlgItem(IDOK));
		DialogStyle::PrepareButton(GetDlgItem(IDCANCEL));
		m_style.Initialize(*this, m_dark);
		auto edit = GetDlgItem(IDC_COMMAND_PALETTE_SEARCH);
		m_list = GetDlgItem(IDC_COMMAND_PALETTE_LIST);
		for (CWindow control : { edit, CWindow(m_list.m_hWnd) })
		{
			control.ModifyStyleEx(WS_EX_CLIENTEDGE | WS_EX_STATICEDGE, 0, SWP_FRAMECHANGED);
			::SetWindowSubclass(control, ControlProc, 0, reinterpret_cast<DWORD_PTR>(this));
		}
		if (!m_style.highContrast)
			DialogStyle::ApplyExplorerTheme(m_list, m_dark);
		Layout();
		RefreshList();
		CenterWindow(GetParent());
		edit.SetFocus();
		return FALSE;
	}

	void Layout(const RECT* suggested = nullptr)
	{
		const auto px = [this](int value) { return m_style.Px(value); };
		MONITORINFO monitor{ sizeof(monitor) };
		::GetMonitorInfoW(::MonitorFromWindow(*this, MONITOR_DEFAULTTONEAREST), &monitor);
		const int available = static_cast<int>(monitor.rcWork.bottom - monitor.rcWork.top);
		const int width = px(488), margin = px(20), content = width - 2 * margin;
		const int rowHeight = px(34), buttonHeight = px(36), buttonWidth = px(116);
		const int editHeight = DialogStyle::Measure(*this, m_style.body, WSTR(IDS_COMMAND_PALETTE_CUE)).cy;
		int y = margin;
		DialogStyle::Place(GetDlgItem(IDC_COMMAND_PALETTE_STATUS), margin, y, content, px(21));
		y += px(26);
		m_searchFrame = { margin, y, margin + content, y + px(38) };
		DialogStyle::Place(GetDlgItem(IDC_COMMAND_PALETTE_SEARCH), margin + px(11), y + (px(38) - editHeight) / 2,
			content - 2 * px(11), editHeight);
		SendDlgItemMessage(IDC_COMMAND_PALETTE_SEARCH, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
		y += px(50);
		// Keep complete rows visible and leave room for the caption on short displays.
		const int rows = std::clamp((available - y - buttonHeight - margin - px(72)) / rowHeight, 3, 8);
		m_list.SetItemHeight(0, rowHeight);
		DialogStyle::Place(m_list, margin, y, content, rows * rowHeight);
		DialogStyle::Place(m_empty, margin, y, content, rows * rowHeight);
		y += rows * rowHeight + px(16);
		DialogStyle::Place(GetDlgItem(IDOK), width - margin - 2 * buttonWidth - px(10), y, buttonWidth, buttonHeight);
		DialogStyle::Place(GetDlgItem(IDCANCEL), width - margin - buttonWidth, y, buttonWidth, buttonHeight);
		DialogStyle::Resize(*this, width, y + buttonHeight + margin, suggested);
	}

	LRESULT OnDpiChanged(UINT, WPARAM wParam, LPARAM lParam, BOOL&)
	{
		m_style.SetDpi(*this, HIWORD(wParam));
		Layout(reinterpret_cast<const RECT*>(lParam));
		Invalidate();
		return TRUE;
	}

	void RefreshList()
	{
		const auto edit = GetDlgItem(IDC_COMMAND_PALETTE_SEARCH);
		std::wstring query(static_cast<size_t>(edit.GetWindowTextLength()) + 1, L'\0');
		edit.GetWindowText(query.data(), static_cast<int>(query.size()));
		const auto matches = [&](const std::wstring& text) {
			return ::FindStringOrdinal(FIND_FROMSTART, text.c_str(), -1, query.c_str(), -1, TRUE) >= 0;
		};
		const bool wasVisible = (m_list.GetStyle() & WS_VISIBLE) != 0;
		if (wasVisible)
			m_list.SetRedraw(FALSE);
		m_hotRow = LB_ERR;
		m_list.ResetContent();
		for (size_t i = 0; i < m_items.size(); ++i)
		{
			const auto& item = m_items[i];
			if (query.front() && !matches(item.m_caption) && !matches(item.m_keywords))
				continue;
			const int row = m_list.AddString(item.m_caption.c_str());
			if (row >= 0)
				m_list.SetItemData(row, i);
		}
		const bool found = m_list.GetCount() > 0;
		if (found)
			m_list.SetCurSel(0);
		if (wasVisible)
			m_list.SetRedraw(TRUE);
		if (found != wasVisible)
		{
			m_list.ShowWindow(found ? SW_SHOWNA : SW_HIDE);
			m_empty.ShowWindow(found ? SW_HIDE : SW_SHOWNA);
		}
		if (found)
			m_list.Invalidate();
		GetDlgItem(IDOK).EnableWindow(found);
	}

	LRESULT OnSearchChanged(WORD, WORD, HWND, BOOL&)
	{
		RefreshList();
		return 0;
	}

	// LB_ITEMFROMPOINT gives the nearest item even in the blank area below the last row.
	int RowAt(LPARAM point) const
	{
		const auto hit = ::SendMessageW(m_list, LB_ITEMFROMPOINT, 0, point);
		const int row = LOWORD(hit);
		RECT rect{};
		if (HIWORD(hit) || row >= m_list.GetCount() || m_list.GetItemRect(row, &rect) == LB_ERR ||
			!::PtInRect(&rect, POINT{ GET_X_LPARAM(point), GET_Y_LPARAM(point) }))
			return LB_ERR;
		return row;
	}

	void SetHotRow(int row)
	{
		if (row == m_hotRow)
			return;
		RECT rect{};
		for (const int index : { m_hotRow, row })
			if (index != LB_ERR && m_list.GetItemRect(index, &rect) != LB_ERR)
				m_list.InvalidateRect(&rect, FALSE);
		m_hotRow = row;
	}

	static LRESULT CALLBACK ControlProc(HWND control, UINT msg, WPARAM key, LPARAM param, UINT_PTR id, DWORD_PTR data)
	{
		auto& dlg = *reinterpret_cast<CCommandPaletteDlg*>(data);
		if (msg == WM_NCDESTROY)
			::RemoveWindowSubclass(control, ControlProc, id);
		else if (control != dlg.m_list)
		{
			if (key == VK_UP || key == VK_DOWN || key == VK_PRIOR || key == VK_NEXT)
			{
				if (msg == WM_GETDLGCODE)
					return ::DefSubclassProc(control, msg, key, param) | DLGC_WANTMESSAGE;
				if (msg == WM_KEYDOWN)
					return dlg.m_list.GetCount() > 0 ? dlg.m_list.SendMessage(msg, key, param) : 0;
			}
		}
		else
		{
			switch (msg)
			{
			case WM_MOUSEMOVE:
			{
				TRACKMOUSEEVENT track{ sizeof(track), TME_LEAVE, control, 0 };
				::TrackMouseEvent(&track);
				dlg.SetHotRow(dlg.RowAt(param));
				break;
			}
			case WM_LBUTTONDOWN:
			case WM_LBUTTONDBLCLK:
				dlg.SetHotRow(dlg.RowAt(param));
				if (dlg.m_hotRow == LB_ERR)
					return 0;
				dlg.m_list.Invalidate(FALSE);
				break;
			case WM_LBUTTONUP:
			case WM_MOUSEWHEEL:
			case WM_VSCROLL:
			{
				// Native scrolling moves rows under a stationary mouse. Keyboard
				// navigation clears hover until the pointer moves again.
				const bool track = msg == WM_LBUTTONUP || dlg.m_hotRow != LB_ERR;
				const auto result = ::DefSubclassProc(control, msg, key, param);
				if (track && ::IsWindow(control))
				{
					POINT point{};
					const bool inside = ::GetCursorPos(&point) && ::WindowFromPoint(point) == control &&
						::ScreenToClient(control, &point);
					dlg.SetHotRow(inside ? dlg.RowAt(MAKELPARAM(point.x, point.y)) : LB_ERR);
				}
				return result;
			}
			case WM_SETFOCUS:
				if (::GetKeyState(VK_TAB) & 0x8000)
					dlg.SetHotRow(LB_ERR);
				break;
			case WM_KEYDOWN:
			case WM_MOUSELEAVE:
			case WM_CANCELMODE:
			case WM_CAPTURECHANGED:
				dlg.SetHotRow(LB_ERR);
				break;
			}
		}
		return ::DefSubclassProc(control, msg, key, param);
	}

	LRESULT OnFocus(WORD, WORD, HWND, BOOL&)
	{
		InvalidateRect(&m_searchFrame, FALSE);
		return 0;
	}

	LRESULT OnClick(UINT, WPARAM, LPARAM point, BOOL& handled)
	{
		if (::PtInRect(&m_searchFrame, POINT{ GET_X_LPARAM(point), GET_Y_LPARAM(point) }))
			GetDlgItem(IDC_COMMAND_PALETTE_SEARCH).SetFocus();
		else
			handled = FALSE;
		return 0;
	}

	LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&)
	{
		CPaintDC dc(*this);
		const bool focused = ::GetFocus() == GetDlgItem(IDC_COMMAND_PALETTE_SEARCH);
		DialogStyle::DrawField(dc, m_searchFrame, m_style.input, m_style.border, m_style.accent,
			m_style.surface, focused, m_style.dpi);
		return 0;
	}

	LRESULT OnColor(UINT msg, WPARAM wParam, LPARAM lParam, BOOL&)
	{
		const auto dc = reinterpret_cast<HDC>(wParam);
		const bool input = msg == WM_CTLCOLOREDIT;
		::SetTextColor(dc, reinterpret_cast<HWND>(lParam) == m_empty ? m_style.muted : m_style.foreground);
		::SetBkColor(dc, input ? m_style.input : m_style.surface);
		return reinterpret_cast<LRESULT>(input ? m_style.field.m_hBrush : m_style.background.m_hBrush);
	}

	LRESULT OnDrawItem(UINT, WPARAM, LPARAM lParam, BOOL&)
	{
		const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
		if (item.CtlType == ODT_BUTTON)
			m_style.DrawButton(item);
		else if (item.CtlType == ODT_LISTBOX && item.itemID != UINT(-1) && item.itemData < m_items.size())
		{
			const bool selected = (item.itemState & ODS_SELECTED) != 0;
			const bool focused = (item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT);
			const bool hot = static_cast<int>(item.itemID) == m_hotRow && ::GetActiveWindow() == m_hWnd;
			const bool down = hot && ::GetCapture() == m_list;
			const auto fill = selected ? DialogStyle::BlendColors(m_style.accent, m_style.foreground,
				m_style.highContrast ? 0 : down ? 52 : hot ? 24 : 0) :
				down ? m_style.pressed : hot ? m_style.hover : m_style.surface;
			const auto text = selected ? m_style.onAccent : m_style.foreground;
			auto rect = item.rcItem;
			::FillRect(item.hDC, &rect, m_style.background);
			::InflateRect(&rect, 0, -m_style.Px(1));
			DialogStyle::RoundBox(item.hDC, rect, fill, focused ? text : fill, focused ? m_style.Px(2) : 0,
				m_style.Px(8), m_style.surface);
			::InflateRect(&rect, -m_style.Px(11), 0);
			const auto old = ::SelectObject(item.hDC, m_style.body.m_hFont);
			::SetBkMode(item.hDC, TRANSPARENT);
			::SetTextColor(item.hDC, text);
			::DrawTextW(item.hDC, m_items[item.itemData].m_caption.c_str(), -1, &rect,
				DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
			::SelectObject(item.hDC, old);
		}
		return TRUE;
	}

	LRESULT OnCloseCmd(WORD, WORD id, HWND, BOOL&)
	{
		if (id == IDCANCEL)
			EndDialog(IDCANCEL);
		else
		{
			const int row = m_list.GetCurSel();
			if (row == LB_ERR)
				return 0;
			const auto index = m_list.GetItemData(row);
			if (index < m_items.size() && m_items[index].m_commandId)
			{
				m_selectedCommandId = m_items[index].m_commandId;
				EndDialog(IDOK);
			}
		}
		return 0;
	}
};
