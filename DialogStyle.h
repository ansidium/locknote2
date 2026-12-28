// Shared visual metrics for LockNote's modal dialogs. GPL-2.0-or-later.
#pragma once

#include <dwmapi.h>
#include <uxtheme.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")

struct DialogStyle
{
	int dpi{ 96 };
	COLORREF surface{}, foreground{}, muted{}, input{}, border{}, accent{}, onAccent{};
	COLORREF hover{}, pressed{}, error{}, warning{}, success{};
	CBrush background, field;
	CFont body, heading, action;
	bool highContrast{};
	UINT primaryButton{ IDOK };

	int Px(int dip) const { return ::MulDiv(dip, dpi, 96); }

	void Initialize(HWND dialog, bool dark)
	{
		HIGHCONTRASTW contrast{};
		contrast.cbSize = sizeof(contrast);
		highContrast = ::SystemParametersInfoW(SPI_GETHIGHCONTRAST, contrast.cbSize, &contrast, 0)
			&& (contrast.dwFlags & HCF_HIGHCONTRASTON);
		if (highContrast)
		{
			surface = input = ::GetSysColor(COLOR_WINDOW);
			foreground = muted = border = error = warning = success = ::GetSysColor(COLOR_WINDOWTEXT);
			accent = ::GetSysColor(COLOR_HIGHLIGHT);
			onAccent = ::GetSysColor(COLOR_HIGHLIGHTTEXT);
			hover = pressed = ::GetSysColor(COLOR_BTNFACE);
		}
		else
		{
			surface = dark ? RGB(35, 39, 45) : RGB(245, 247, 250);
			input = dark ? RGB(28, 31, 36) : RGB(255, 255, 255);
			foreground = dark ? RGB(236, 240, 245) : RGB(27, 34, 44);
			muted = dark ? RGB(185, 196, 209) : RGB(75, 88, 104);
			border = dark ? RGB(103, 117, 131) : RGB(130, 141, 154);
			accent = dark ? RGB(116, 193, 255) : RGB(0, 103, 184);
			onAccent = dark ? RGB(12, 31, 45) : RGB(255, 255, 255);
			hover = dark ? RGB(51, 60, 72) : RGB(230, 238, 246);
			pressed = dark ? RGB(63, 76, 91) : RGB(214, 225, 238);
			error = dark ? RGB(255, 153, 146) : RGB(171, 42, 33);
			warning = dark ? RGB(255, 204, 102) : RGB(131, 80, 0);
			success = dark ? RGB(137, 219, 167) : RGB(21, 107, 58);

			const BOOL darkCaption = dark;
			::DwmSetWindowAttribute(dialog, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkCaption, sizeof(darkCaption));
			::DwmSetWindowAttribute(dialog, DWMWA_CAPTION_COLOR, &surface, sizeof(surface));
		}
		background.CreateSolidBrush(surface);
		field.CreateSolidBrush(input);
		SetDpi(dialog, static_cast<int>(::GetDpiForWindow(dialog)));
	}

	void SetDpi(HWND dialog, int newDpi)
	{
		dpi = newDpi > 0 ? newDpi : 96;
		auto makeFont = [&](CFont& font, int height, int weight, LPCWSTR face) {
			LOGFONTW lf{};
			lf.lfHeight = -Px(height);
			lf.lfWeight = weight;
			lf.lfQuality = CLEARTYPE_QUALITY;
			wcscpy_s(lf.lfFaceName, face);
			if (font.m_hFont)
				font.DeleteObject();
			font.CreateFontIndirectW(&lf);
		};
		makeFont(body, 14, FW_NORMAL, L"Segoe UI");
		makeFont(heading, 19, FW_SEMIBOLD, L"Segoe UI");
		makeFont(action, 14, FW_SEMIBOLD, L"Segoe UI");
		for (HWND item = ::GetWindow(dialog, GW_CHILD); item; item = ::GetWindow(item, GW_HWNDNEXT))
			::SendMessageW(item, WM_SETFONT, reinterpret_cast<WPARAM>(body.m_hFont), FALSE);
	}

	static void ApplyExplorerTheme(HWND control, bool dark)
	{
		if (control)
			::SetWindowTheme(control, dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
	}

	static void Place(HWND item, int x, int y, int width, int height)
	{
		::SetWindowPos(item, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
	}

	static void Resize(HWND dialog, int width, int height, const RECT* suggested = nullptr)
	{
		RECT window{}, client{};
		::GetWindowRect(dialog, &window);
		::GetClientRect(dialog, &client);
		const RECT& origin = suggested ? *suggested : window;
		::SetWindowPos(dialog, nullptr, origin.left, origin.top,
			width + window.right - window.left - client.right,
			height + window.bottom - window.top - client.bottom, SWP_NOZORDER | SWP_NOACTIVATE);
	}

	static SIZE Measure(HWND dialog, HFONT font, const std::wstring& text)
	{
		CClientDC dc(dialog);
		const auto previous = dc.SelectFont(font);
		SIZE extent{};
		::GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &extent);
		dc.SelectFont(previous);
		return extent;
	}

	static int TextHeight(HWND dialog, HFONT font, const std::wstring& text, int width, UINT flags = 0)
	{
		CClientDC dc(dialog);
		const auto previous = dc.SelectFont(font);
		RECT rc{ 0, 0, width, 0 };
		::DrawTextW(dc, text.c_str(), -1, &rc, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | flags);
		dc.SelectFont(previous);
		return static_cast<int>(rc.bottom);
	}

	static COLORREF BlendColors(const COLORREF base, const COLORREF tint, const BYTE accentAlpha)
	{
		const BYTE baseAlpha = static_cast<BYTE>(255 - accentAlpha);
		const int r = (GetRValue(base) * baseAlpha + GetRValue(tint) * accentAlpha) / 255;
		const int g = (GetGValue(base) * baseAlpha + GetGValue(tint) * accentAlpha) / 255;
		const int b = (GetBValue(base) * baseAlpha + GetBValue(tint) * accentAlpha) / 255;
		return RGB(r, g, b);
	}

	// Only the perimeter needs coverage blending. Keep large fills native to GDI.
	static void RoundBox(HDC dc, RECT rect, COLORREF fill, COLORREF stroke, int width, int diameter, COLORREF surround)
	{
		const auto brush = static_cast<HBRUSH>(::GetStockObject(DC_BRUSH));
		const COLORREF previous = ::SetDCBrushColor(dc, fill);
		auto layer = [&](COLORREF color, COLORREF base, int radius)
		{
			if (::IsRectEmpty(&rect))
				return;
			const int limit = static_cast<int>((std::min)(rect.right - rect.left, rect.bottom - rect.top)) / 2;
			radius = std::clamp(radius, 0, limit);
			RECT middle{ rect.left, rect.top + radius, rect.right, rect.bottom - radius };
			::SetDCBrushColor(dc, color);
			::FillRect(dc, &middle, brush);
			for (int row = 0; row < radius; ++row)
			{
				const double y = radius - row - 0.5;
				const double inset = radius - std::sqrt(radius * radius - y * y);
				const int x = static_cast<int>(inset);
				const auto edge = BlendColors(color, base, static_cast<BYTE>((inset - x) * 255));
				for (LONG line : { rect.top + row, rect.bottom - row - 1 })
				{
					RECT span{ rect.left + x, line, rect.right - x, line + 1 };
					::SetDCBrushColor(dc, color);
					::FillRect(dc, &span, brush);
					::SetDCBrushColor(dc, edge);
					RECT left{ span.left, line, span.left + 1, line + 1 };
					RECT right{ span.right - 1, line, span.right, line + 1 };
					::FillRect(dc, &left, brush);
					::FillRect(dc, &right, brush);
				}
			}
		};
		if (width > 0 && stroke != fill)
		{
			layer(stroke, surround, diameter / 2);
			::InflateRect(&rect, -width, -width);
			layer(fill, stroke, diameter / 2 - width);
		}
		else
		{
			layer(fill, surround, diameter / 2);
		}
		::SetDCBrushColor(dc, previous);
	}

	static void DrawField(HDC dc, const RECT& rect, COLORREF fill, COLORREF border,
		COLORREF accent, COLORREF surround, bool focused, int dpi)
	{
		const int diameter = ::MulDiv(10, dpi, 96);
		RoundBox(dc, rect, fill, border, 1, diameter, surround);
		// Keep the focus line inside the rounded bottom edge without changing the layout.
		const int thickness = ::MulDiv(focused ? 2 : 1, dpi, 96);
		if (!focused && thickness <= 1) return;
		const int saved = ::SaveDC(dc);
		if (!saved) return;
		const auto line = focused ? accent : border;
		::IntersectClipRect(dc, rect.left, rect.bottom - thickness, rect.right, rect.bottom);
		RoundBox(dc, rect, line, line, 0, diameter, surround);
		::RestoreDC(dc, saved);
	}

	static bool InsideButton(HWND button, LPARAM position)
	{
		const POINT pt{ static_cast<short>(LOWORD(position)), static_cast<short>(HIWORD(position)) };
		RECT client{};
		return ::GetClientRect(button, &client) && ::PtInRect(&client, pt);
	}

	// A dialog may appear under a stationary pointer before its first mouse move.
	static bool BeginTrackingLeave(HWND button)
	{
		TRACKMOUSEEVENT state{ sizeof(state), TME_QUERY, button, 0 };
		if (::TrackMouseEvent(&state) && state.hwndTrack == button && (state.dwFlags & TME_LEAVE)) return false;
		state = { sizeof(state), TME_LEAVE, button, 0 };
		return ::TrackMouseEvent(&state) != FALSE;
	}

	static LRESULT CALLBACK TrackButton(HWND button, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR edit)
	{
		switch (msg)
		{
		case WM_GETDLGCODE:
			// BS_OWNERDRAW hides the push-button type from the dialog manager.
			// Route Enter to the focused button instead of the default action.
			if (wParam == VK_RETURN)
				return ::DefSubclassProc(button, msg, wParam, lParam) | DLGC_WANTMESSAGE;
			break;
		case WM_KEYDOWN:
			if (wParam == VK_RETURN)
			{
				if (!(lParam & (1L << 30)) && ::IsWindowEnabled(button))
					::SendMessageW(::GetParent(button), WM_COMMAND, MAKEWPARAM(::GetDlgCtrlID(button), BN_CLICKED),
						reinterpret_cast<LPARAM>(button));
				return 0;
			}
			break;
		case WM_CHAR:
			if (wParam == VK_RETURN) return 0;
			break;
		case WM_MOUSEMOVE:
			// Captured buttons still receive moves outside their bounds.
			if (InsideButton(button, lParam) && BeginTrackingLeave(button))
				::InvalidateRect(button, nullptr, FALSE);
			break;
		case WM_SETFOCUS:
		case WM_KILLFOCUS:
		case WM_THEMECHANGED:
		case WM_MOUSELEAVE:
		case WM_CAPTURECHANGED:
		case WM_CANCELMODE:
		case WM_SHOWWINDOW:
		case WM_ENABLE:
		case WM_UPDATEUISTATE:
			::InvalidateRect(button, nullptr, FALSE);
			break;
		case WM_LBUTTONUP:
			if (edit && ::GetCapture() == button && InsideButton(button, lParam))
			{
				// Return a mouse click to its field. Space keeps keyboard focus on the button.
				const auto result = ::DefSubclassProc(button, msg, wParam, lParam);
				if (::GetFocus() == button && ::IsWindowEnabled(reinterpret_cast<HWND>(edit)))
					::SetFocus(reinterpret_cast<HWND>(edit));
				return result;
			}
			break;
		case WM_NCDESTROY:
			::RemoveWindowSubclass(button, TrackButton, id);
			break;
		}
		return ::DefSubclassProc(button, msg, wParam, lParam);
	}

	static void PrepareButton(HWND button, HWND edit = nullptr)
	{
		CWindow(button).ModifyStyle(BS_TYPEMASK, BS_OWNERDRAW | WS_TABSTOP);
		::SetWindowSubclass(button, TrackButton, 0, reinterpret_cast<DWORD_PTR>(edit));
	}

	// Two circular arcs share the same centre line. Blend a one-pixel fringe at any DPI.
	void DrawEye(HDC dc, const RECT& box, COLORREF ink, COLORREF fill, bool hide) const
	{
		const int side = Px(20);
		const int left = (box.left + box.right - side) / 2;
		const int top = (box.top + box.bottom - side) / 2;
		const double scale = side / 20.0;
		for (int row = 0; row < side; ++row)
		{
			const double y = (row + 0.5) / scale - 10;
			for (int col = 0; col < side; ++col)
			{
				const double x = (col + 0.5) / scale - 10;
				const double lid = std::abs(y) + 4.0;
				double distance = (std::min)(std::abs(std::sqrt(x * x + lid * lid) - 10.0),
					std::abs(std::sqrt(x * x + y * y) - 2.5));
				if (hide)
				{
					const double slash = std::abs(x - y) / std::sqrt(2.0);
					if (slash < 2.2)
						distance = (std::max)(slash, std::abs(x + y) / std::sqrt(2.0) - 10.0);
				}
				const double coverage = (0.75 - distance) * scale + 0.5;
				if (coverage > 0)
					::SetPixelV(dc, left + col, top + row, BlendColors(fill, ink,
						static_cast<BYTE>(255 * (std::min)(1.0, coverage))));
			}
		}
	}

	void DrawButton(const DRAWITEMSTRUCT& item, bool reveal = false, bool visible = false) const
	{
		const HDC dc = item.hDC;
		const bool disabled = (item.itemState & ODS_DISABLED) || !::IsWindowEnabled(item.hwndItem);
		const bool active = ::GetActiveWindow() == ::GetAncestor(item.hwndItem, GA_ROOT);
		const bool focused = active && !disabled && (item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT);
		const bool primary = item.CtlID == primaryButton && !disabled;
		POINT cursor{};
		const HWND captured = ::GetCapture();
		const bool hot = active && !disabled && (!captured || captured == item.hwndItem) &&
			::GetCursorPos(&cursor) && ::WindowFromPoint(cursor) == item.hwndItem;
		if (hot) BeginTrackingLeave(item.hwndItem);
		const bool dragging = captured == item.hwndItem && (::GetKeyState(VK_LBUTTON) & 0x8000);
		const bool down = active && !disabled && (item.itemState & ODS_SELECTED) && (!dragging || hot);
		const COLORREF base = reveal ? input : surface;
		const COLORREF fill = disabled ? surface : primary ?
			BlendColors(accent, foreground, down ? 52 : hot ? 24 : 0) : down ? pressed : hot ? hover : input;
		const COLORREF ink = disabled ? muted : primary ? onAccent : reveal ? (visible ? accent : muted) : foreground;
		const COLORREF stroke = primary || reveal ? fill : disabled ? BlendColors(surface, border, 120) : hot ? muted : border;
		RECT rect = item.rcItem;
		::FillRect(dc, &rect, reveal ? field.m_hBrush : background.m_hBrush);
		if (focused)
		{
			RoundBox(dc, rect, base, foreground, Px(1), Px(12), base);
			::InflateRect(&rect, -Px(2), -Px(2));
		}
		RoundBox(dc, rect, fill, stroke, 1, Px(8), base);
		if (reveal)
		{
			DrawEye(dc, rect, ink, fill, visible);
			return;
		}
		std::array<wchar_t, 160> caption{};
		::GetWindowTextW(item.hwndItem, caption.data(), static_cast<int>(caption.size()));
		const auto oldFont = ::SelectObject(dc, primary ? action.m_hFont : body.m_hFont);
		::SetBkMode(dc, TRANSPARENT);
		::SetTextColor(dc, ink);
		const UINT flags = DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS;
		::DrawTextW(dc, caption.data(), -1, &rect, (item.itemState & ODS_NOACCEL) ? flags | DT_HIDEPREFIX : flags);
		::SelectObject(dc, oldFont);
	}
};
