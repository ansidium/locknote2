// Shared visual metrics for LockNote's modal dialogs. GPL-2.0-or-later.
#pragma once

#include <dwmapi.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#pragma comment(lib, "dwmapi.lib")

struct DialogStyle
{
	int dpi{ 96 };
	COLORREF surface{}, foreground{}, muted{}, input{}, border{}, accent{}, onAccent{};
	COLORREF hover{}, pressed{}, error{}, warning{}, success{};
	CBrush background, field;
	CFont body, heading, icons;

	int Px(int dip) const { return ::MulDiv(dip, dpi, 96); }

	void Initialize(HWND dialog, bool dark)
	{
		HIGHCONTRASTW contrast{};
		contrast.cbSize = sizeof(contrast);
		const bool highContrast = ::SystemParametersInfoW(SPI_GETHIGHCONTRAST, contrast.cbSize, &contrast, 0)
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
			border = dark ? RGB(92, 102, 116) : RGB(171, 183, 197);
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
		makeFont(heading, 18, FW_SEMIBOLD, L"Segoe UI");
		makeFont(icons, 16, FW_NORMAL, L"Segoe MDL2 Assets");
		for (HWND item = ::GetWindow(dialog, GW_CHILD); item; item = ::GetWindow(item, GW_HWNDNEXT))
			::SendMessageW(item, WM_SETFONT, reinterpret_cast<WPARAM>(body.m_hFont), FALSE);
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

	static int TextHeight(HWND dialog, HFONT font, const std::wstring& text, int width)
	{
		CClientDC dc(dialog);
		const auto previous = dc.SelectFont(font);
		RECT rc{ 0, 0, width, 0 };
		::DrawTextW(dc, text.c_str(), -1, &rc, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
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

	static LRESULT CALLBACK TrackButton(HWND button, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR)
	{
		if (msg == WM_MOUSEMOVE)
		{
			TRACKMOUSEEVENT state{ sizeof(state), TME_QUERY, button, 0 };
			if (!::TrackMouseEvent(&state) || !(state.dwFlags & TME_LEAVE))
			{
				state = { sizeof(state), TME_LEAVE, button, 0 };
				::TrackMouseEvent(&state);
				::InvalidateRect(button, nullptr, FALSE);
			}
		}
		else if (msg == WM_MOUSELEAVE)
			::InvalidateRect(button, nullptr, FALSE);
		else if (msg == WM_NCDESTROY)
			::RemoveWindowSubclass(button, TrackButton, id);
		return ::DefSubclassProc(button, msg, wParam, lParam);
	}

	static void PrepareButton(HWND button)
	{
		CWindow(button).ModifyStyle(BS_TYPEMASK, BS_OWNERDRAW | WS_TABSTOP);
		::SetWindowSubclass(button, TrackButton, 0, 0);
	}

	void DrawButton(const DRAWITEMSTRUCT& item, LPCWSTR glyph = nullptr, bool active = false) const
	{
		const auto dc = item.hDC;
		const bool down = (item.itemState & ODS_SELECTED) != 0;
		const bool focused = (item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT);
		const bool disabled = (item.itemState & ODS_DISABLED) != 0;
		const bool primary = item.CtlID == IDOK && !disabled;
		POINT cursor{};
		const bool hot = !disabled && ::GetCursorPos(&cursor) && ::WindowFromPoint(cursor) == item.hwndItem;
		const COLORREF fill = primary ? accent : down || active ? pressed : hot ? hover : input;
		const COLORREF stroke = primary ? fill : focused ? accent : glyph ? fill : border;
		const COLORREF ink = primary ? onAccent : active ? accent : disabled || glyph ? muted : foreground;
		RECT rect = item.rcItem;
		::FillRect(dc, &rect, glyph ? field.m_hBrush : background.m_hBrush);
		RoundBox(dc, rect, fill, stroke, focused ? Px(2) : 1, Px(10), glyph ? input : surface);
		if (primary && (focused || hot || down))
		{
			::InflateRect(&rect, -Px(3), -Px(3));
			RoundBox(dc, rect, down ? onAccent : accent, focused || hot ? onAccent : accent, 1, Px(6), accent);
		}

		std::array<wchar_t, 160> caption{};
		if (!glyph)
			::GetWindowTextW(item.hwndItem, caption.data(), static_cast<int>(caption.size()));
		const auto oldFont = ::SelectObject(dc, glyph ? icons.m_hFont : body.m_hFont);
		::SetBkMode(dc, TRANSPARENT);
		::SetTextColor(dc, down && primary ? accent : ink);
		const UINT flags = DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS;
		::DrawTextW(dc, glyph ? glyph : caption.data(), -1, &rect,
			(item.itemState & ODS_NOACCEL) ? flags | DT_HIDEPREFIX : flags);
		::SelectObject(dc, oldFont);
	}
};
