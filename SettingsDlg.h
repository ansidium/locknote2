// LockNote 2 — settings are staged until Apply. GPL-2.0-or-later.
#pragma once

#include "DialogStyle.h"
#include "utils.h"

class CSettingsDlg : public CDialogImpl<CSettingsDlg>
{
public:
	enum { IDD = IDD_SETTINGS };
	struct Values
	{
		ThemeMode theme;
		std::string font;
		int size;
		bool wrap, toolbar;
	};

	CSettingsDlg(Values value, bool dark, bool systemDark)
		: m_value(std::move(value)), m_dark(dark), m_systemDark(systemDark) {}

	const Values& Value() const { return m_value; }

	BEGIN_MSG_MAP(CSettingsDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInit)
		MESSAGE_HANDLER(WM_DPICHANGED, OnDpiChanged)
		MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_CTLCOLORDLG, OnColor)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColor)
		MESSAGE_HANDLER(WM_CTLCOLORBTN, OnColor)
		MESSAGE_HANDLER(WM_CTLCOLORLISTBOX, OnColor)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		NOTIFY_HANDLER(IDC_SETTINGS_LIGHT, NM_CUSTOMDRAW, OnToggleDraw)
		NOTIFY_HANDLER(IDC_SETTINGS_DARK, NM_CUSTOMDRAW, OnToggleDraw)
		NOTIFY_HANDLER(IDC_SETTINGS_SYSTEM, NM_CUSTOMDRAW, OnToggleDraw)
		NOTIFY_HANDLER(IDC_SETTINGS_WRAP, NM_CUSTOMDRAW, OnToggleDraw)
		NOTIFY_HANDLER(IDC_SETTINGS_TOOLBAR, NM_CUSTOMDRAW, OnToggleDraw)
		COMMAND_ID_HANDLER(IDC_SETTINGS_THEME, OnSection)
		COMMAND_ID_HANDLER(IDC_SETTINGS_FONT, OnSection)
		COMMAND_RANGE_HANDLER(IDC_SETTINGS_LIGHT, IDC_SETTINGS_SYSTEM, OnTheme)
		COMMAND_HANDLER(IDC_SETTINGS_FACE, CBN_SELCHANGE, OnFont)
		COMMAND_HANDLER(IDC_SETTINGS_SIZE, CBN_SELCHANGE, OnFont)
		COMMAND_ID_HANDLER(IDOK, OnClose)
		COMMAND_ID_HANDLER(IDCANCEL, OnClose)
	END_MSG_MAP()

private:
	Values m_value;
	bool m_dark, m_systemDark;
	bool m_themeOpen{ true }, m_fontOpen{ true };
	static constexpr int minSize = 9, maxSize = 48;
	DialogStyle m_style;
	CFont m_preview, m_icons;
	RECT m_themeCard{}, m_fontCard{};
	int Px(int value) const { return m_style.Px(value); }

	static std::wstring Label(UINT id)
	{
		auto text = WSTR(id);
		std::erase(text, L'&');
		return text;
	}

	static UINT ThemeLabel(ThemeMode mode)
	{
		return mode == ThemeMode::Dark ? IDS_THEME_DARK :
			mode == ThemeMode::Light ? IDS_THEME_LIGHT : IDS_THEME_SYSTEM;
	}

	void LoadChoices()
	{
		CComboBox face(GetDlgItem(IDC_SETTINGS_FACE).m_hWnd);
		CClientDC dc(*this);
		for (auto name : { NAME_FONT_CONSOLAS, NAME_FONT_CASCADIA_CODE, NAME_FONT_COURIER_NEW,
			NAME_FONT_LUCIDA_CONSOLE, NAME_FONT_ARIAL, NAME_FONT_TAHOMA, NAME_FONT_VERDANA })
		{
			const auto family = utf8_to_wstring(name);
			LOGFONTW lf{};
			lf.lfCharSet = DEFAULT_CHARSET;
			wcscpy_s(lf.lfFaceName, family.c_str());
			CFont probe;
			if (!probe.CreateFontIndirectW(&lf)) continue;
			auto before = dc.SelectFont(probe);
			wchar_t actual[LF_FACESIZE]{};
			::GetTextFaceW(dc, LF_FACESIZE, actual);
			dc.SelectFont(before);
			if (!_wcsicmp(actual, lf.lfFaceName))
				face.AddString(family.c_str());
		}
		auto selected = face.FindStringExact(-1, utf8_to_wstring(m_value.font).c_str());
		face.SetCurSel(selected == CB_ERR ? 0 : selected);
		CComboBox size(GetDlgItem(IDC_SETTINGS_SIZE).m_hWnd);
		m_value.size = std::clamp(m_value.size, minSize, maxSize);
		for (int points = minSize; points <= maxSize; ++points)
			size.AddString(std::to_wstring(points).c_str());
		size.SetCurSel(m_value.size - minSize);
		ReadFont();
	}

	void SetColors()
	{
		if (m_style.background.m_hBrush) m_style.background.DeleteObject();
		if (m_style.field.m_hBrush) m_style.field.DeleteObject();
		m_style.Initialize(*this, m_dark);
		if (m_dark && !m_style.highContrast)
		{
			// Cards sit above the page surface. Keep their labels and native controls on one color.
			m_style.input = DialogStyle::BlendColors(m_style.surface, m_style.foreground, 10);
			m_style.field.DeleteObject();
			m_style.field.CreateSolidBrush(m_style.input);
		}
		for (int id : { IDC_SETTINGS_LIGHT, IDC_SETTINGS_DARK, IDC_SETTINGS_SYSTEM, IDC_SETTINGS_WRAP,
			IDC_SETTINGS_TOOLBAR, IDC_SETTINGS_FACE, IDC_SETTINGS_SIZE })
		{
			const HWND item = GetDlgItem(id);
			DialogStyle::ApplyExplorerTheme(item, m_dark && !m_style.highContrast);
			if (id == IDC_SETTINGS_FACE || id == IDC_SETTINGS_SIZE)
			{
				COMBOBOXINFO info{ sizeof(info) };
				if (::GetComboBoxInfo(item, &info))
					DialogStyle::ApplyExplorerTheme(info.hwndList, m_dark && !m_style.highContrast);
			}
		}
	}

	void UpdatePreview()
	{
		auto label = GetDlgItem(IDC_SETTINGS_PREVIEW);
		LOGFONTW lf{};
		lf.lfHeight = -::MulDiv(m_value.size, m_style.dpi, 72);
		lf.lfCharSet = DEFAULT_CHARSET;
		lf.lfQuality = CLEARTYPE_QUALITY;
		const auto family = utf8_to_wstring(m_value.font);
		wcsncpy_s(lf.lfFaceName, family.c_str(), _TRUNCATE);
		CFont next;
		if (next.CreateFontIndirectW(&lf))
		{
			label.SetFont(next, FALSE);
			if (m_preview.m_hFont) m_preview.DeleteObject();
			m_preview.Attach(next.Detach());
		}
		label.Invalidate();
		GetDlgItem(IDC_SETTINGS_FONT).Invalidate();
	}

	void SetFonts()
	{
		GetDlgItem(IDC_SETTINGS_TITLE).SetFont(m_style.heading, FALSE);
		GetDlgItem(IDC_SETTINGS_EDITOR).SetFont(m_style.action, FALSE);
		LOGFONTW lf{};
		lf.lfHeight = -Px(16);
		wcscpy_s(lf.lfFaceName, L"Segoe MDL2 Assets");
		if (m_icons.m_hFont) m_icons.DeleteObject();
		m_icons.CreateFontIndirectW(&lf);
		for (int id : { IDC_SETTINGS_FACE, IDC_SETTINGS_SIZE })
		{
			SendDlgItemMessage(id, CB_SETITEMHEIGHT, 0, Px(28));
			SendDlgItemMessage(id, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), Px(26));
		}
		UpdatePreview();
	}

	LRESULT OnInit(UINT, WPARAM, LPARAM, BOOL&)
	{
		SetDlgItemText(IDC_SETTINGS_TITLE, WSTR(IDS_NOTE_SETTINGS).c_str());
		SetDlgItemText(IDC_SETTINGS_THEME, WSTR(IDS_MENU_THEME).c_str());
		SetDlgItemText(IDC_SETTINGS_LIGHT, WSTR(IDS_THEME_LIGHT).c_str());
		SetDlgItemText(IDC_SETTINGS_DARK, WSTR(IDS_THEME_DARK).c_str());
		SetDlgItemText(IDC_SETTINGS_SYSTEM, WSTR(IDS_THEME_SYSTEM).c_str());
		SetDlgItemText(IDC_SETTINGS_FONT, Label(IDS_MENU_FONT).c_str());
		SetDlgItemText(IDC_SETTINGS_FAMILY, WSTR(IDS_SETTINGS_FAMILY).c_str());
		SetDlgItemText(IDC_SETTINGS_POINTS, Label(IDS_MENU_FONT_SIZE).c_str());
		SetDlgItemText(IDC_SETTINGS_SAMPLE_LABEL, WSTR(IDS_SETTINGS_PREVIEW).c_str());
		SetDlgItemText(IDC_SETTINGS_PREVIEW, WSTR(IDS_SETTINGS_SAMPLE).c_str());
		SetDlgItemText(IDC_SETTINGS_EDITOR, WSTR(IDS_SETTINGS_EDITOR).c_str());
		SetDlgItemText(IDC_SETTINGS_WRAP, WSTR(IDS_NOTE_WRAP).c_str());
		SetDlgItemText(IDC_SETTINGS_TOOLBAR, WSTR(IDS_SETTINGS_TOOLBAR).c_str());
		SetDlgItemText(IDOK, WSTR(IDS_SETTINGS_APPLY).c_str());
		SetDlgItemText(IDCANCEL, WSTR(IDS_CANCEL).c_str());
		for (int id : { IDC_SETTINGS_THEME, IDC_SETTINGS_FONT, IDOK, IDCANCEL })
			DialogStyle::PrepareButton(GetDlgItem(id));
		CheckRadioButton(IDC_SETTINGS_LIGHT, IDC_SETTINGS_SYSTEM,
			m_value.theme == ThemeMode::Dark ? IDC_SETTINGS_DARK :
			m_value.theme == ThemeMode::Light ? IDC_SETTINGS_LIGHT : IDC_SETTINGS_SYSTEM);
		CheckDlgButton(IDC_SETTINGS_WRAP, m_value.wrap ? BST_CHECKED : BST_UNCHECKED);
		CheckDlgButton(IDC_SETTINGS_TOOLBAR, m_value.toolbar ? BST_CHECKED : BST_UNCHECKED);
		SetColors();
		LoadChoices();
		for (int id : { IDC_SETTINGS_FACE, IDC_SETTINGS_SIZE })
			::SetWindowSubclass(GetDlgItem(id), ComboProc, 0, reinterpret_cast<DWORD_PTR>(this));
		SetFonts();
		Layout();
		CenterWindow(GetParent());
		GetDlgItem(IDC_SETTINGS_THEME).SetFocus();
		return FALSE;
	}

	void Layout(const RECT* suggested = nullptr)
	{
		MONITORINFO monitor{ sizeof(monitor) };
		::GetMonitorInfoW(::MonitorFromWindow(*this, MONITOR_DEFAULTTONEAREST), &monitor);
		const RECT& work = monitor.rcWork;
		RECT window{}, client{};
		GetWindowRect(&window);
		GetClientRect(&client);
		const int room = work.bottom - work.top - (window.bottom - window.top - client.bottom) - Px(8);
		const bool compact = room < Px(616), tight = room < Px(530), shortScreen = room < Px(444);
		// On a short display keep the last opened section accessible above the actions.
		if (shortScreen && m_themeOpen && m_fontOpen)
		{
			if (::GetFocus() == GetDlgItem(IDC_SETTINGS_THEME)) m_fontOpen = false;
			else m_themeOpen = false;
		}
		const int margin = Px(shortScreen ? 8 : compact ? 14 : 22), gap = Px(shortScreen ? 4 : compact ? 6 : 8);
		const int width = (std::min)(Px(556), static_cast<int>(work.right - work.left) - Px(24));
		const int content = width - 2 * margin, inset = Px(16), inner = content - 2 * inset;
		const int row = Px(shortScreen ? 34 : compact ? 38 : 46), line = Px(20), x = margin + inset;
		const auto place = [&](int id, int left, int top, int cx, int cy, bool show = true) {
			auto item = GetDlgItem(id);
			if (show) DialogStyle::Place(item, left, top, cx, cy);
			item.ShowWindow(show ? SW_SHOWNA : SW_HIDE);
		};
		const bool visible = IsWindowVisible() != FALSE;
		if (visible) SetRedraw(FALSE);
		SetWindowTextW(WSTR(tight ? IDS_NOTE_SETTINGS : IDR_MAINFRAME).c_str());
		int y = margin;
		place(IDC_SETTINGS_TITLE, margin, y, content, Px(26), !tight);
		if (!tight) y += Px(compact ? 34 : 40);

		m_themeCard = { margin, y, margin + content, y + row };
		place(IDC_SETTINGS_THEME, margin, y, content, row);
		y += row;
		const bool vertical = room >= Px(680);
		const int option = Px(30);
		int left = x;
		for (int id : { IDC_SETTINGS_LIGHT, IDC_SETTINGS_DARK, IDC_SETTINGS_SYSTEM })
		{
			const int choiceWidth = vertical ? inner : id == IDC_SETTINGS_SYSTEM ? x + inner - left : inner * 3 / 10;
			place(id, left, y, choiceWidth, option, m_themeOpen);
			if (vertical && m_themeOpen) y += option;
			if (!vertical) left += choiceWidth;
		}
		if (m_themeOpen) y += (vertical ? 0 : option) + gap;
		m_themeCard.bottom = y;
		y += gap;

		m_fontCard = { margin, y, margin + content, y + row };
		place(IDC_SETTINGS_FONT, margin, y, content, row);
		y += row;
		const int sizeWidth = (std::min)(inner / 2, (std::max)(Px(128),
			static_cast<int>(DialogStyle::Measure(*this, m_style.body, Label(IDS_MENU_FONT_SIZE)).cx) + gap));
		const int faceWidth = inner - sizeWidth - Px(14), sizeX = x + inner - sizeWidth;
		place(IDC_SETTINGS_FAMILY, x, y, faceWidth, line, m_fontOpen);
		place(IDC_SETTINGS_POINTS, sizeX, y, sizeWidth, line, m_fontOpen);
		const int box = y + line + Px(4);
		place(IDC_SETTINGS_FACE, x, box, faceWidth, Px(240), m_fontOpen);
		place(IDC_SETTINGS_SIZE, sizeX, box, sizeWidth, Px(240), m_fontOpen);
		const int sample = box + Px(compact ? 36 : 44);
		place(IDC_SETTINGS_SAMPLE_LABEL, x, sample, inner, line, m_fontOpen && !tight);
		const int sampleTop = sample + (tight ? 0 : line);
		// A fixed preview keeps the combo and its open list steady when the size changes.
		const int sampleHeight = ::MulDiv(maxSize, m_style.dpi, 72) + Px(20);
		place(IDC_SETTINGS_PREVIEW, x, sampleTop, inner, sampleHeight, m_fontOpen);
		if (m_fontOpen) y = sampleTop + sampleHeight + gap;
		m_fontCard.bottom = y;

		y += gap;
		place(IDC_SETTINGS_EDITOR, margin, y + gap, content, line, !tight);
		if (!tight) y += line + 2 * gap;
		place(IDC_SETTINGS_WRAP, margin, y, content, row);
		y += row + gap;
		place(IDC_SETTINGS_TOOLBAR, margin, y, content, row);
		y += row + margin;
		const int action = (std::min)(Px(120), (content - gap) / 2);
		place(IDOK, width - margin - 2 * action - gap, y, action, Px(36));
		place(IDCANCEL, width - margin - action, y, action, Px(36));
		DialogStyle::Resize(*this, width, y + Px(36) + margin, suggested);
		GetWindowRect(&window);
		if (window.bottom > work.bottom)
			SetWindowPos(nullptr, window.left, (std::max)(work.top, work.bottom - (window.bottom - window.top)),
				0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
		if (visible)
		{
			SetRedraw(TRUE);
			RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_FRAME | RDW_UPDATENOW);
		}
	}

	LRESULT OnSection(WORD, WORD id, HWND, BOOL&)
	{
		auto& open = id == IDC_SETTINGS_FONT ? m_fontOpen : m_themeOpen;
		open = !open;
		GetDlgItem(id).SetFocus();
		Layout();
		return 0;
	}

	LRESULT OnTheme(WORD code, WORD id, HWND, BOOL&)
	{
		if (code != BN_CLICKED) return 0;
		m_value.theme = id == IDC_SETTINGS_LIGHT ? ThemeMode::Light :
			id == IDC_SETTINGS_DARK ? ThemeMode::Dark : ThemeMode::System;
		const bool dark = m_value.theme == ThemeMode::System ? m_systemDark : m_value.theme == ThemeMode::Dark;
		if (dark != m_dark)
		{
			m_dark = dark;
			SetColors();
			SetFonts();
		}
		RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
		return 0;
	}

	void ReadFont()
	{
		wchar_t name[LF_FACESIZE]{};
		if (GetDlgItemText(IDC_SETTINGS_FACE, name, LF_FACESIZE)) m_value.font = wchar_to_utf8(name);
		const int choice = static_cast<int>(SendDlgItemMessage(IDC_SETTINGS_SIZE, CB_GETCURSEL));
		if (choice >= 0 && choice <= maxSize - minSize) m_value.size = choice + minSize;
	}

	LRESULT OnFont(WORD, WORD, HWND, BOOL&)
	{
		ReadFont();
		UpdatePreview();
		GetDlgItem(IDC_SETTINGS_FACE).Invalidate(FALSE);
		GetDlgItem(IDC_SETTINGS_SIZE).Invalidate(FALSE);
		return 0;
	}

	LRESULT OnClose(WORD, WORD id, HWND, BOOL&)
	{
		if (id == IDOK)
		{
			ReadFont();
			m_value.wrap = IsDlgButtonChecked(IDC_SETTINGS_WRAP) == BST_CHECKED;
			m_value.toolbar = IsDlgButtonChecked(IDC_SETTINGS_TOOLBAR) == BST_CHECKED;
		}
		EndDialog(id);
		return 0;
	}

	LRESULT OnDpiChanged(UINT, WPARAM wParam, LPARAM lParam, BOOL&)
	{
		m_style.SetDpi(*this, HIWORD(wParam));
		SetFonts();
		Layout(reinterpret_cast<const RECT*>(lParam));
		return TRUE;
	}

	LRESULT OnActivate(UINT, WPARAM, LPARAM, BOOL& handled)
	{
		RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
		handled = FALSE;
		return 0;
	}

	LRESULT OnColor(UINT message, WPARAM wParam, LPARAM lParam, BOOL&)
	{
		const auto dc = reinterpret_cast<HDC>(wParam);
		const int id = message == WM_CTLCOLORDLG ? 0 : ::GetDlgCtrlID(reinterpret_cast<HWND>(lParam));
		const bool card = id == IDC_SETTINGS_FAMILY || id == IDC_SETTINGS_POINTS || id == IDC_SETTINGS_SAMPLE_LABEL ||
			id == IDC_SETTINGS_PREVIEW || message == WM_CTLCOLORBTN || message == WM_CTLCOLORLISTBOX;
		::SetTextColor(dc, card && message == WM_CTLCOLORSTATIC && id != IDC_SETTINGS_PREVIEW ?
			m_style.muted : m_style.foreground);
		::SetBkColor(dc, card ? m_style.input : m_style.surface);
		return reinterpret_cast<LRESULT>(card ? m_style.field.m_hBrush : m_style.background.m_hBrush);
	}

	LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&)
	{
		CPaintDC dc(*this);
		RECT client{};
		GetClientRect(&client);
		::FillRect(dc, &client, m_style.background);
		for (const RECT& card : { m_themeCard, m_fontCard })
			DialogStyle::RoundBox(dc, card, m_style.input, m_style.input, 0, Px(12), m_style.surface);
		return 0;
	}

	void DrawRow(HWND button, HDC dc, RECT bounds, bool down, bool focus) const
	{
		if (!button || !dc) return;
		const int id = ::GetDlgCtrlID(button);
		const bool radio = id >= IDC_SETTINGS_LIGHT && id <= IDC_SETTINGS_SYSTEM;
		const bool theme = id == IDC_SETTINGS_THEME;
		const bool section = theme || id == IDC_SETTINGS_FONT;
		const bool expanded = section && (theme ? m_themeOpen : m_fontOpen);
		const bool checked = !section && ::SendMessageW(button, BM_GETCHECK, 0, 0) == BST_CHECKED;
		POINT cursor{};
		const HWND captured = ::GetCapture();
		const bool active = ::GetActiveWindow() == m_hWnd;
		const bool hot = active && (!captured || captured == button) &&
			::GetCursorPos(&cursor) && ::WindowFromPoint(cursor) == button;
		if (hot && section) DialogStyle::BeginTrackingLeave(button);
		if (captured == button && !hot) down = false;
		const auto fill = down ? m_style.pressed : hot ? m_style.hover : m_style.input;
		const int saved = ::SaveDC(dc);
		::FillRect(dc, &bounds, radio ? m_style.field.m_hBrush : m_style.background.m_hBrush);
		const int bottom = bounds.bottom;
		if (expanded)
		{
			::IntersectClipRect(dc, 0, 0, bounds.right, bottom);
			bounds.bottom += Px(8);
		}
		DialogStyle::RoundBox(dc, bounds, fill, fill, 0, Px(12), radio ? m_style.input : m_style.surface);
		bounds.bottom = bottom;
		if (active && focus)
			DialogStyle::RoundBox(dc, bounds, fill, m_style.foreground, Px(2), Px(12), fill);

		const int edge = bounds.right - Px(16), center = bottom / 2;
		::SetBkMode(dc, TRANSPARENT);
		const auto text = [&](HFONT face, COLORREF ink, const wchar_t* value, int left, int right, UINT align) {
			::SelectObject(dc, face);
			::SetTextColor(dc, ink);
			RECT box{ left, 0, right, bottom };
			::DrawTextW(dc, value, -1, &box, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX | align);
		};
		wchar_t title[128]{};
		::GetWindowTextW(button, title, static_cast<int>(std::size(title)));
		if (radio)
		{
			const int x = Px(12), radius = Px(8), dot = Px(down ? 4 : 3);
			const RECT ring{ x - radius, center - radius, x + radius, center + radius };
			const auto color = checked ? m_style.accent : fill;
			DialogStyle::RoundBox(dc, ring, color, checked ? color : m_style.muted, Px(1), 2 * radius, fill);
			if (checked)
			{
				const RECT mark{ x - dot, center - dot, x + dot, center + dot };
				DialogStyle::RoundBox(dc, mark, m_style.onAccent, m_style.onAccent, 0, 2 * dot, color);
			}
			text(m_style.body, m_style.foreground, title, Px(28), bounds.right, DT_LEFT);
			::RestoreDC(dc, saved);
			return;
		}
		const wchar_t* glyph = theme ? L"\uE790" : section ? L"\uE8D2" :
			id == IDC_SETTINGS_WRAP ? L"\uE8E4" : L"\uE8FD";
		text(m_icons, m_style.foreground, glyph, Px(12), Px(36), DT_CENTER);
		const int right = section ? edge - Px(30) : edge - Px(50);
		const auto label = section ? (theme ? WSTR(ThemeLabel(m_value.theme)) :
			utf8_to_wstring(m_value.font) + L"  " + std::to_wstring(m_value.size)) :
			WSTR(checked ? IDS_SETTINGS_ON : IDS_SETTINGS_OFF);
		const int summary = (std::min)(static_cast<int>(DialogStyle::Measure(m_hWnd, m_style.body, label).cx),
			static_cast<int>(bounds.right / 2));
		text(m_style.body, m_style.foreground, title, Px(44), right - summary - Px(12), DT_LEFT);
		text(m_style.body, m_style.muted, label.c_str(), right - summary - 1, right, DT_RIGHT);
		if (section)
			text(m_icons, m_style.muted, expanded ? L"\uE70E" : L"\uE70D", edge - Px(20), edge, DT_CENTER);
		else
		{
			const int size = Px(20), radius = Px(down ? 7 : 6);
			const int x = edge - Px(38), knob = checked ? edge - size / 2 : x + size / 2;
			const auto color = checked ? m_style.accent : fill;
			const RECT track{ x, center - size / 2, edge, center - size / 2 + size };
			DialogStyle::RoundBox(dc, track, color, checked ? color : m_style.muted, Px(1), size, fill);
			const RECT dot{ knob - radius, center - radius, knob + radius, center + radius };
			const auto ink = checked ? m_style.onAccent : m_style.muted;
			DialogStyle::RoundBox(dc, dot, ink, ink, 0, 2 * radius, color);
		}
		::RestoreDC(dc, saved);
	}

	LRESULT OnToggleDraw(int, LPNMHDR header, BOOL&)
	{
		// Native radio buttons and checkboxes retain their keyboard and accessibility behavior.
		const auto& draw = *reinterpret_cast<NMCUSTOMDRAW*>(header);
		if (draw.dwDrawStage != CDDS_PREPAINT || m_style.highContrast) return CDRF_DODEFAULT;
		const HWND item = header->hwndFrom;
		const bool focus = ::GetFocus() == item && !(::SendMessageW(item, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
		DrawRow(item, draw.hdc, draw.rc, (draw.uItemState & CDIS_SELECTED) != 0, focus);
		return CDRF_SKIPDEFAULT;
	}

	// Owner-drawing just the list item leaves a white arrow and border in dark mode.
	// Keep the native dropdown, keyboard handling and accessible value intact.
	void DrawCombo(HWND box, HDC dc) const
	{
		const int saved = ::SaveDC(dc);
		RECT rect{};
		::GetClientRect(box, &rect);
		POINT cursor{};
		const bool active = ::GetActiveWindow() == m_hWnd;
		const bool hover = active && ::GetCursorPos(&cursor) && ::WindowFromPoint(cursor) == box;
		const bool open = ::SendMessageW(box, CB_GETDROPPEDSTATE, 0, 0) != 0;
		const bool focus = active && (::GetFocus() == box || open);
		const auto fill = open ? m_style.pressed : hover ? m_style.hover : m_style.surface;
		::FillRect(dc, &rect, m_style.field);
		DialogStyle::DrawField(dc, rect, fill, hover ? m_style.muted : m_style.border,
			m_style.accent, m_style.input, focus, m_style.dpi);
		::SetBkMode(dc, TRANSPARENT);
		::SetTextColor(dc, m_style.muted);
		::SelectObject(dc, m_icons);
		RECT arrow{ rect.right - Px(28), 0, rect.right - Px(6), rect.bottom };
		::DrawTextW(dc, open ? L"\uE70E" : L"\uE70D", -1, &arrow, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
		rect.left += Px(10);
		rect.right = arrow.left;
		wchar_t value[LF_FACESIZE]{};
		::GetWindowTextW(box, value, LF_FACESIZE);
		::SelectObject(dc, m_style.body);
		::SetTextColor(dc, m_style.foreground);
		::DrawTextW(dc, value, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
		::RestoreDC(dc, saved);
	}

	static LRESULT CALLBACK ComboProc(HWND box, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
	{
		const auto* self = reinterpret_cast<const CSettingsDlg*>(data);
		if (msg == WM_NCDESTROY) ::RemoveWindowSubclass(box, ComboProc, id);
		if (!self->m_style.highContrast)
		{
			switch (msg)
			{
			case WM_ERASEBKGND: return TRUE;
			case WM_PAINT:
				if (!wp)
				{
					CPaintDC dc(box);
					self->DrawCombo(box, dc);
					return 0;
				}
				[[fallthrough]];
			case WM_PRINT:
			case WM_PRINTCLIENT:
				if (wp) self->DrawCombo(box, reinterpret_cast<HDC>(wp));
				return 0;
			case WM_MOUSEMOVE:
				if (DialogStyle::BeginTrackingLeave(box)) ::InvalidateRect(box, nullptr, FALSE);
				break;
			case WM_MOUSELEAVE:
			case WM_SETFOCUS:
			case WM_KILLFOCUS:
			case WM_CAPTURECHANGED:
			case CB_SETCURSEL:
			case CB_SHOWDROPDOWN:
				::InvalidateRect(box, nullptr, FALSE);
				break;
			}
		}
		return ::DefSubclassProc(box, msg, wp, lp);
	}

	LRESULT OnDrawItem(UINT, WPARAM, LPARAM lParam, BOOL&)
	{
		const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
		if (item.CtlType == ODT_COMBOBOX)
		{
			CComboBox box(item.hwndItem);
			const bool selected = (item.itemState & ODS_SELECTED) != 0;
			const auto ink = selected ? m_style.onAccent : m_style.foreground;
			const auto background = selected ? m_style.accent : m_style.input;
			const int saved = ::SaveDC(item.hDC);
			::SetDCBrushColor(item.hDC, background);
			::FillRect(item.hDC, &item.rcItem, static_cast<HBRUSH>(::GetStockObject(DC_BRUSH)));
			const int index = static_cast<int>(item.itemID);
			const int length = index >= 0 ? box.GetLBTextLen(index) : 0;
			if (length > 0)
			{
				std::wstring label(static_cast<size_t>(length) + 1, L'\0');
				box.GetLBText(index, label.data());
				::SelectObject(item.hDC, m_style.body);
				::SetBkMode(item.hDC, TRANSPARENT);
				::SetTextColor(item.hDC, ink);
				RECT rect = item.rcItem;
				rect.left += Px(8);
				::DrawTextW(item.hDC, label.c_str(), -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
			}
			::RestoreDC(item.hDC, saved);
		}
		else if (item.CtlID == IDC_SETTINGS_THEME || item.CtlID == IDC_SETTINGS_FONT)
			DrawRow(item.hwndItem, item.hDC, item.rcItem, (item.itemState & ODS_SELECTED) != 0,
				(item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT));
		else m_style.DrawButton(item);
		return TRUE;
	}
};
