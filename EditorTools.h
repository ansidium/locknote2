// LockNote 2 — native formatting controls and contextual commands. GPL-2.0-or-later.
#pragma once
#include "DialogStyle.h"

namespace LockNote
{
	class EditorTools : public CWindowImpl<EditorTools>
	{
	public:
		DECLARE_WND_CLASS_EX(L"LockNote2.EditorTools", 0, -1)

		struct State
		{
			bool undo{}, redo{}, selected{}, hasText{}, paste{};
			size_t rows{}, columns{};
			bool indent{}, outdent{};
			int currentList{};
		};

		static constexpr int Grid = 5;
		static_assert(ID_MD_GRID_LAST - ID_MD_GRID_FIRST + 1 == Grid * Grid);
		static constexpr int Height = 40;

		BEGIN_MSG_MAP(EditorTools)
			MESSAGE_HANDLER(WM_ERASEBKGND, Erase)
			MESSAGE_HANDLER(WM_PAINT, Paint)
			MESSAGE_HANDLER(WM_PRINTCLIENT, Paint)
			MESSAGE_HANDLER(WM_DRAWITEM, Draw)
			MESSAGE_HANDLER(WM_COMMAND, Click)
			MESSAGE_HANDLER(WM_ACTIVATE, Activate)
			MESSAGE_HANDLER(WM_MOUSEMOVE, MouseMove)
			MESSAGE_HANDLER(WM_MOUSELEAVE, MouseMove)
		END_MSG_MAP()

		void Initialize(HWND frame, HWND editor, bool dark, HFONT icons, bool popup)
		{
			m_frame = frame;
			m_editor = editor;
			m_icons = icons;
			m_popup = popup;
			if (!m_hWnd)
			{
				Create(frame, CWindow::rcDefault, nullptr, WS_CLIPCHILDREN | WS_CLIPSIBLINGS |
					(popup ? WS_POPUP : WS_CHILD), popup ? WS_EX_TOOLWINDOW : 0,
					popup ? 0U : static_cast<UINT>(IDC_FORMAT_BAR));
				if (!m_hWnd) return;
			}
			else
			{
				if (popup) Dismiss();
				m_style.background.DeleteObject();
				m_style.field.DeleteObject();
			}
			m_style.Initialize(*this, dark);
			m_style.SetDpi(*this, static_cast<int>(::GetDpiForWindow(frame)));
			if (popup)
			{
				const DWM_WINDOW_CORNER_PREFERENCE round = DWMWCP_ROUNDSMALL;
				::DwmSetWindowAttribute(*this, DWMWA_WINDOW_CORNER_PREFERENCE, &round, sizeof(round));
			}
			if (!m_tips)
			{
				m_tips = ::CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, TOOLTIPS_CLASSW, nullptr,
					WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, *this, nullptr, _Module.GetModuleInstance(), nullptr);
			}
			DialogStyle::ApplyExplorerTheme(m_tips, dark);
			// WS_CLIPCHILDREN excludes the owner-drawn buttons from a parent-only repaint.
			RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_NOERASE | RDW_ALLCHILDREN);
		}

		void SetHistory(bool undo, bool redo)
		{
			if (!m_hWnd) return;
			Enable(ID_EDIT_UNDO, undo);
			Enable(ID_NOTE_REDO, redo);
		}

		int LayoutBar(int top, int width, bool visible)
		{
			if (!m_hWnd) return 0;
			if (!visible)
			{
				ShowWindow(SW_HIDE);
				return 0;
			}
			const int height = Px(Height);
			const int side = Px(32), gap = Px(2), inset = Px(12);
			SetWindowPos(nullptr, 0, top, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
			m_lines.clear();
			int x = inset;
			auto group = [&]() {
				x += Px(6);
				m_lines.push_back({ x, Px(10), x + 1, height - Px(10) });
				x += Px(8);
			};
			auto tool = [&](int id, int label, LPCWSTR glyph, bool arrow = false) {
				const int w = side + (arrow ? Px(15) : 0);
				Add(id, label, glyph, x, Px(4), w, side, true);
				x += w + gap;
			};
			tool(ID_EDIT_UNDO, IDS_MENUITEM_UNDO, L"\uE7A7");
			tool(ID_NOTE_REDO, IDS_NOTE_REDO, L"\uE7A6");
			group();
			tool(ID_MD_HEADINGS, IDS_MD_HEADING, L"H", true);
			tool(ID_MD_LISTS, IDS_MD_LISTS, L"\uE8FD", true);
			group();
			tool(ID_MARKDOWN_BOLD, IDS_MD_BOLD, L"B");
			tool(ID_MARKDOWN_ITALIC, IDS_MD_ITALIC, L"I");
			tool(ID_MARKDOWN_STRIKE, IDS_MD_STRIKE, L"S");
			group();
			tool(ID_MD_TABLE, IDS_MD_TABLE, L"\uE80A", true);
			x = width - inset - side;
			tool(ID_NOTE_SETTINGS, IDS_NOTE_SETTINGS, L"\uE713");
			m_lines.push_back({ 0, height - 1, width, height });
			ShowWindow(SW_SHOWNOACTIVATE);
			Invalidate(FALSE);
			return height;
		}

		bool Contains(HWND child) const { return m_hWnd && (child == m_hWnd || ::IsChild(m_hWnd, child)); }
		bool Open() const { return m_hWnd && IsWindowVisible(); }
		void Dismiss()
		{
			if (Open()) ShowWindow(SW_HIDE);
		}

		void Popup(int kind, RECT anchor, const State& state, bool keyboard, bool nested = false)
		{
			if (!m_hWnd) return;
			Dismiss();
			m_grid = -1;
			m_kind = kind;
			m_currentList = state.currentList;
			m_nested = nested;
			if (!kind)
			{
				m_contextAnchor = anchor;
				m_contextState = state;
			}
			else if (nested) anchor = m_contextAnchor;
			m_lines.clear();
			while (HWND button = ::GetWindow(m_hWnd, GW_CHILD))
			{
				if (m_tips)
				{
					TOOLINFOW ti{ sizeof(ti) };
					ti.hwnd = *this;
					ti.uFlags = TTF_IDISHWND;
					ti.uId = reinterpret_cast<UINT_PTR>(button);
					::SendMessageW(m_tips, TTM_DELTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
				}
				::DestroyWindow(button);
			}
			m_buttons.clear();
			MONITORINFO monitor{sizeof(monitor)};
			if (!::GetMonitorInfoW(::MonitorFromRect(&anchor, MONITOR_DEFAULTTONEAREST), &monitor)) return;
			const RECT work = monitor.rcWork;
			const int pad = Px(6);
			int row = Px(33);
			if (kind == ID_MD_TABLE && state.rows)
			{
				constexpr int rows = ID_MD_DELETE_TABLE - ID_MD_ROW_ABOVE + 1;
				const int available = work.bottom - work.top - 2 * pad - 3 * (Px(4) + Px(5));
				row = std::clamp(available / rows, Px(21), row);
			}
			int y = pad;
			int width = Px(256);
			auto divider = [&]() {
				y += Px(4);
				m_lines.push_back({ pad + Px(6), y, width - pad - Px(6), y + 1 });
				y += Px(5);
			};
			auto item = [&](int id, int label, LPCWSTR glyph = L"", bool enabled = true) {
				Add(id, label, glyph, pad, y, width - 2 * pad, row, false);
				Enable(id, enabled);
				y += row;
			};
			switch (kind)
			{
			case ID_MD_HEADINGS:
				width = Px(278);
				for (int i = 0; i < 6; ++i)
				{
					const int height = Px(45 - 2 * i);
					Add(ID_MD_H1 + i, IDS_MD_HEADING, L"", pad, y, width - 2 * pad, height, false);
					y += height;
				}
				divider();
				item(ID_MD_PARAGRAPH, IDS_MD_PARAGRAPH);
				break;
			case ID_MD_LISTS:
				width = Px(280);
				item(ID_MD_BULLET, IDS_MD_BULLET, L"\uE8FD");
				item(ID_MD_NUMBER, IDS_MD_NUMBER, L"1.");
				item(ID_MD_TASK, IDS_MD_TASK, L"\uE73A");
				divider();
				item(ID_MD_INDENT, IDS_MD_INDENT, L"\uE72A", state.indent);
				item(ID_MD_OUTDENT, IDS_MD_OUTDENT, L"\uE72B", state.outdent);
				break;
			case ID_MD_TABLE:
				if (!state.rows)
				{
					const int cell = Px(36);
					width = 2 * pad + cell * Grid;
					y += row;
					for (int j = 0; j < Grid; ++j)
					{
						for (int i = 0; i < Grid; ++i)
							Add(ID_MD_GRID_FIRST + j * Grid + i, IDS_MD_INSERT_TABLE, L"", pad + i * cell, y, cell, cell, true);
						y += cell;
					}
					break;
				}
				width = Px(275);
				item(ID_MD_ROW_ABOVE, IDS_MD_ROW_ABOVE, L"\uE74A");
				item(ID_MD_ROW_BELOW, IDS_MD_ROW_BELOW, L"\uE74B");
				item(ID_MD_COLUMN_LEFT, IDS_MD_COLUMN_LEFT, L"\uE76B");
				item(ID_MD_COLUMN_RIGHT, IDS_MD_COLUMN_RIGHT, L"\uE76C");
				divider();
				item(ID_MD_ALIGN_LEFT, IDS_MD_ALIGN_LEFT, L"\uE8E4");
				item(ID_MD_ALIGN_CENTER, IDS_MD_ALIGN_CENTER, L"\uE8E3");
				item(ID_MD_ALIGN_RIGHT, IDS_MD_ALIGN_RIGHT, L"\uE8E2");
				item(ID_MD_FORMAT_TABLE, IDS_MD_FORMAT_TABLE, L"\uE80A");
				divider();
				item(ID_MD_SELECT_ROW, IDS_MD_SELECT_ROW);
				item(ID_MD_SELECT_TABLE, IDS_MD_SELECT_TABLE);
				divider();
				item(ID_MD_DELETE_ROW, IDS_MD_DELETE_ROW, L"\uE74D", state.rows > 1);
				item(ID_MD_DELETE_COLUMN, IDS_MD_DELETE_COLUMN, L"\uE74D", state.columns > 1);
				item(ID_MD_DELETE_TABLE, IDS_MD_DELETE_TABLE, L"\uE74D");
				break;
			default:
				width = Px(282);
				{
					const int slot = (width - 2 * pad) / 5;
					int x = pad;
					auto quick = [&](int id, int label, LPCWSTR glyph, bool enabled) {
						Add(id, label, glyph, x, y, slot, Px(38), true);
						Enable(id, enabled);
						x += slot;
					};
					quick(ID_EDIT_CUT, IDS_MENUITEM_CUT, L"\uE8C6", state.selected);
					quick(ID_EDIT_COPY, IDS_MENUITEM_COPY, L"\uE8C8", state.selected);
					quick(ID_EDIT_PASTE, IDS_MENUITEM_PASTE, L"\uE77F", state.paste);
					quick(ID_EDIT_SELECT_ALL, IDS_MENUITEM_SELECT_ALL, L"\uE8B3", state.hasText);
					quick(ID_MD_DELETE, IDS_MD_DELETE, L"\uE74D", state.selected);
					y += Px(38);
				}
				divider();
				item(ID_EDIT_UNDO, IDS_MENUITEM_UNDO, L"\uE7A7", state.undo);
				item(ID_NOTE_REDO, IDS_NOTE_REDO, L"\uE7A6", state.redo);
				divider();
				item(ID_MD_HEADINGS, IDS_MD_HEADING, L"H");
				item(ID_MD_LISTS, IDS_MD_LISTS, L"\uE8FD");
				item(ID_MD_TABLE, state.rows ? IDS_MD_TABLE : IDS_MD_INSERT_TABLE, L"\uE80A");
				divider();
				item(ID_EDIT_FIND, IDS_MENUITEM_FIND, L"\uE721");
				item(ID_EDIT_REPLACE_PANEL, IDS_MENUITEM_REPLACE_PANEL, L"\u21C4");
				break;
			}
			const int height = y + pad;
			const LONG x = std::clamp(anchor.left, work.left, (std::max)(work.left, work.right - width));
			const LONG below = anchor.bottom + Px(4);
			const LONG above = anchor.top - height - Px(4);
			const LONG top = below + height <= work.bottom ? below : (std::max)(work.top, (std::min)(above, work.bottom - height));
			SetWindowPos(HWND_TOP, x, top, width, height, SWP_SHOWWINDOW);
			SetActiveWindow();
			if (keyboard) FocusFirst();
			else ::SetFocus(*this);
		}

		void FocusFirst()
		{
			if (Open()) MoveFocus(VK_HOME);
		}

		bool Filter(const MSG& msg)
		{
			if (!Open()) return false;
			if (m_popup && (msg.message == WM_LBUTTONDOWN || msg.message == WM_RBUTTONDOWN ||
				msg.message == WM_MBUTTONDOWN || msg.message == WM_NCLBUTTONDOWN) && !Contains(msg.hwnd))
			{
				const bool toggle = m_kind && ::GetDlgCtrlID(msg.hwnd) == m_kind;
				Close();
				return toggle;
			}
			if (msg.message != WM_KEYDOWN || (!m_popup && !Contains(msg.hwnd))) return false;
			if (m_nested && (msg.wParam == VK_ESCAPE || (msg.wParam == VK_LEFT && !GetDlgItem(ID_MD_GRID_FIRST))))
			{
				const int previous = m_kind;
				Popup(0, m_contextAnchor, m_contextState, false);
				GetDlgItem(previous).SetFocus();
				return true;
			}
			const int id = ::GetDlgCtrlID(msg.hwnd);
			if (id == ID_MD_HEADINGS || id == ID_MD_LISTS || id == ID_MD_TABLE)
			{
				if (msg.wParam == VK_RETURN || msg.wParam == VK_SPACE || msg.wParam == static_cast<WPARAM>(m_popup ? VK_RIGHT : VK_DOWN))
				{
					if (!(msg.lParam & (1L << 30)))
					{
						Close();
						::PostMessageW(m_frame, WM_COMMAND, MAKEWPARAM(id, 1), reinterpret_cast<LPARAM>(msg.hwnd));
					}
					return true;
				}
			}
			switch (msg.wParam)
			{
			case VK_ESCAPE: case VK_F6:
				Close();
				return true;
			case VK_HOME: case VK_END: case VK_TAB: case VK_UP: case VK_DOWN: case VK_RIGHT: case VK_LEFT:
				MoveFocus(static_cast<UINT>(msg.wParam));
				return true;
			case VK_RETURN: case VK_SPACE:
				if (!(msg.lParam & (1L << 30)))
				{
					const HWND target = m_grid >= 0 ? GetDlgItem(ID_MD_GRID_FIRST + m_grid).m_hWnd : msg.hwnd;
					if (target != m_hWnd && Contains(target)) ::SendMessageW(target, BM_CLICK, 0, 0);
				}
				return true;
			}
			return false;
		}

	private:
		struct Tool
		{
			std::wstring name, glyph;
			bool compact{};
		};
		DialogStyle m_style;
		HWND m_frame{}, m_editor{}, m_tips{};
		HFONT m_icons{};
		std::map<int, Tool> m_buttons;
		std::vector<RECT> m_lines;
		int m_grid{ -1 }, m_kind{}, m_currentList{};
		bool m_popup{}, m_nested{};
		RECT m_contextAnchor{};
		State m_contextState{};

		int Px(int dip) const { return m_style.Px(dip); }

		static std::wstring Dimensions(int index)
		{
			return std::to_wstring(index % Grid + 1) + L" × " + std::to_wstring(index / Grid + 1);
		}

		void Enable(int id, bool enabled)
		{
			const HWND button = GetDlgItem(id);
			if (button && !!::IsWindowEnabled(button) != enabled) ::EnableWindow(button, enabled);
		}

		void Add(int id, int label, LPCWSTR glyph, int x, int y, int width, int height, bool compact)
		{
			auto& tool = m_buttons[id];
			auto name = WSTR(label);
			name.erase(std::remove(name.begin(), name.end(), L'&'), name.end());
			if (const auto i = name.find(L'\t'); i != name.npos) name.erase(i);
			if (id >= ID_MD_H1 && id <= ID_MD_H6) name += L" " + std::to_wstring(id - ID_MD_H1 + 1);
			if (id >= ID_MD_GRID_FIRST && id <= ID_MD_GRID_LAST)
				name += L" " + Dimensions(id - ID_MD_GRID_FIRST);
			switch (id)
			{
			case ID_MARKDOWN_BOLD: name += L"  Ctrl+B"; break;
			case ID_MARKDOWN_ITALIC: name += L"  Ctrl+I"; break;
			case ID_MARKDOWN_STRIKE: name += L"  Ctrl+Shift+X"; break;
			case ID_NOTE_SETTINGS: name += L"  Ctrl+,"; break;
			default: break;
			}
			HWND button = GetDlgItem(id);
			const bool changed = !button || tool.name != name;
			if (changed) tool = { std::move(name), glyph, compact };
			if (!button)
			{
				button = ::CreateWindowExW(0, L"BUTTON", tool.name.c_str(), WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
					x, y, width, height, *this, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), _Module.GetModuleInstance(), nullptr);
				if (!button) return;
				DialogStyle::PrepareButton(button);
				if (id >= ID_MD_GRID_FIRST && id <= ID_MD_GRID_LAST)
					::SetWindowSubclass(button, CellProc, 1, reinterpret_cast<DWORD_PTR>(this));
			}
			else
			{
				DialogStyle::Place(button, x, y, width, height);
				if (changed) ::SetWindowTextW(button, tool.name.c_str());
			}
			if (changed && compact && m_tips && (id < ID_MD_GRID_FIRST || id > ID_MD_GRID_LAST))
			{
				TOOLINFOW ti{ sizeof(ti) };
				ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
				ti.hwnd = *this;
				ti.uId = reinterpret_cast<UINT_PTR>(button);
				ti.lpszText = tool.name.data();
				::SendMessageW(m_tips, TTM_DELTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
				::SendMessageW(m_tips, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
			}
		}

		static LRESULT CALLBACK CellProc(HWND cell, UINT msg, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data)
		{
			auto& owner = *reinterpret_cast<EditorTools*>(data);
			if (msg == WM_MOUSEMOVE || msg == WM_SETFOCUS)
				owner.Highlight(::GetDlgCtrlID(cell) - ID_MD_GRID_FIRST);
			if (msg == WM_MOUSELEAVE && ::GetFocus() != cell && owner.m_grid == ::GetDlgCtrlID(cell) - ID_MD_GRID_FIRST)
				owner.Highlight(owner.FocusedCell());
			if (msg == WM_NCDESTROY) ::RemoveWindowSubclass(cell, CellProc, id);
			return ::DefSubclassProc(cell, msg, w, l);
		}

		int FocusedCell() const
		{
			const HWND focus = ::GetFocus();
			const int id = Contains(focus) ? ::GetDlgCtrlID(focus) : 0;
			return id >= ID_MD_GRID_FIRST && id <= ID_MD_GRID_LAST ? id - ID_MD_GRID_FIRST : -1;
		}

		void Highlight(int index)
		{
			if (m_grid == index) return;
			m_grid = index;
			RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
		}

		void MoveFocus(UINT key)
		{
			const HWND focus = m_grid >= 0 ? GetDlgItem(ID_MD_GRID_FIRST + m_grid).m_hWnd : ::GetFocus();
			const int id = focus ? ::GetDlgCtrlID(focus) : 0;
			const bool backwards = key == VK_END || key == VK_UP || key == VK_LEFT ||
				(key == VK_TAB && (::GetKeyState(VK_SHIFT) & 0x8000));
			if (id >= ID_MD_GRID_FIRST && id <= ID_MD_GRID_LAST && (key == VK_UP || key == VK_DOWN))
			{
				const int next = (id - ID_MD_GRID_FIRST + (backwards ? -Grid : Grid) + Grid * Grid) % (Grid * Grid);
				GetDlgItem(ID_MD_GRID_FIRST + next).SetFocus();
				Highlight(next);
				return;
			}
			const HWND start = key == VK_HOME || key == VK_END || !Contains(focus) || focus == m_hWnd ? nullptr : focus;
			if (HWND next = ::GetNextDlgTabItem(*this, start, backwards)) ::SetFocus(next);
			if (m_grid >= 0) Highlight(FocusedCell());
		}

		void Close()
		{
			if (m_popup) Dismiss();
			::SetActiveWindow(m_frame);
			::SetFocus(m_editor);
		}

		LRESULT Activate(UINT, WPARAM w, LPARAM, BOOL& handled)
		{
			if (m_popup && LOWORD(w) == WA_INACTIVE) Dismiss();
			handled = FALSE;
			return 0;
		}

		LRESULT MouseMove(UINT, WPARAM, LPARAM, BOOL&)
		{
			if (m_grid >= 0) Highlight(FocusedCell());
			return 0;
		}

		LRESULT Click(UINT, WPARAM w, LPARAM l, BOOL&)
		{
			if (HIWORD(w) != BN_CLICKED || !l) return 0;
			const auto button = reinterpret_cast<HWND>(l);
			if (::GetParent(button) != m_hWnd || !::IsWindowEnabled(button)) return 0;
			Close();
			// Dispatch after the button releases capture, before rebuilding this popup.
			::PostMessageW(m_frame, WM_COMMAND, LOWORD(w), reinterpret_cast<LPARAM>(button));
			return 0;
		}

		LRESULT Erase(UINT, WPARAM, LPARAM, BOOL&) { return TRUE; }
		LRESULT Paint(UINT, WPARAM w, LPARAM, BOOL&)
		{
			PAINTSTRUCT ps{};
			HDC dc = w ? reinterpret_cast<HDC>(w) : BeginPaint(&ps);
			if (!dc) return 0;
			RECT bounds{};
			GetClientRect(&bounds);
			::FillRect(dc, &bounds, m_style.background);
			const auto old = ::SetDCBrushColor(dc, DialogStyle::BlendColors(m_style.surface, m_style.foreground, 34));
			const auto brush = static_cast<HBRUSH>(::GetStockObject(DC_BRUSH));
			for (const RECT& line : m_lines) ::FillRect(dc, &line, brush);
			if (m_popup) ::FrameRect(dc, &bounds, brush);
			::SetDCBrushColor(dc, old);
			if (m_popup && GetDlgItem(ID_MD_GRID_FIRST))
			{
				bounds.top = Px(6);
				bounds.bottom = bounds.top + Px(33);
				const auto label = m_grid < 0 ? WSTR(IDS_MD_INSERT_TABLE) : Dimensions(m_grid);
				const int saved = ::SaveDC(dc);
				::SetBkMode(dc, TRANSPARENT);
				::SelectObject(dc, m_style.action);
				::SetTextColor(dc, m_style.foreground);
				::DrawTextW(dc, label.c_str(), -1, &bounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
				::RestoreDC(dc, saved);
			}
			if (!w) EndPaint(&ps);
			return 0;
		}

		LRESULT Draw(UINT, WPARAM, LPARAM l, BOOL&)
		{
			const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(l);
			const int id = static_cast<int>(item.CtlID);
			const auto it = m_buttons.find(id);
			if (it == m_buttons.end()) return FALSE;
			const auto& t = it->second;
			const auto dc = item.hDC;
			RECT box = item.rcItem;
			const HWND capture = ::GetCapture();
			POINT cursor{};
			const bool disabled = item.itemState & ODS_DISABLED;
			const bool hot = !disabled && (!capture || capture == item.hwndItem) && ::GetCursorPos(&cursor)
				&& ::WindowFromPoint(cursor) == item.hwndItem;
			const bool down = (item.itemState & ODS_SELECTED) && (!capture || hot);
			const bool focus = (item.itemState & ODS_FOCUS) && capture != item.hwndItem &&
				(m_grid < 0 || id == ID_MD_GRID_FIRST + m_grid);
			const bool cell = id >= ID_MD_GRID_FIRST && id <= ID_MD_GRID_LAST;
			const int pos = id - ID_MD_GRID_FIRST;
			const bool selected = cell && m_grid >= 0 && pos / Grid <= m_grid / Grid && pos % Grid <= m_grid % Grid;
			const COLORREF fill = down ? m_style.pressed : selected ? DialogStyle::BlendColors(m_style.input, m_style.accent, 92) :
				hot ? m_style.hover : cell ? m_style.input : m_style.surface;
			::FillRect(dc, &box, m_style.background);
			const int inset = Px(cell ? 2 : 1);
			::InflateRect(&box, -inset, -inset);
			DialogStyle::RoundBox(dc, box, fill, focus || selected ? m_style.accent : cell ? m_style.border : fill,
				focus ? Px(2) : 1, Px(9), m_style.surface);
			if (cell) return TRUE;
			const int saved = ::SaveDC(dc);
			::SetBkMode(dc, TRANSPARENT);
			::SetTextColor(dc, disabled ? DialogStyle::BlendColors(m_style.surface, m_style.foreground, 110) :
				id == ID_MD_DELETE_TABLE ? m_style.error : m_style.foreground);
			const bool arrow = id == ID_MD_HEADINGS || id == ID_MD_LISTS || id == ID_MD_TABLE;
			const bool heading = id >= ID_MD_H1 && id <= ID_MD_H6;
			constexpr UINT flags = DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER;
			CFont emphasis;
			HFONT font = m_style.body;
			if (heading || id == ID_MD_HEADINGS || id == ID_MARKDOWN_BOLD || id == ID_MARKDOWN_ITALIC || id == ID_MARKDOWN_STRIKE)
			{
				LOGFONTW lf{};
				m_style.body.GetLogFont(&lf);
				lf.lfHeight = -Px(heading ? 24 - (id - ID_MD_H1) * 2 : 17);
				lf.lfWeight = id == ID_MARKDOWN_BOLD ? FW_BOLD : FW_SEMIBOLD;
				lf.lfItalic = id == ID_MARKDOWN_ITALIC;
				lf.lfStrikeOut = id == ID_MARKDOWN_STRIKE;
				if (emphasis.CreateFontIndirectW(&lf)) font = emphasis;
			}
			if (arrow)
			{
				RECT chevron = box;
				chevron.left = box.right - Px(16);
				::SelectObject(dc, m_icons);
				::DrawTextW(dc, t.compact ? L"\uE96E" : L"\uE970", -1, &chevron, flags | DT_CENTER);
				box.right -= Px(13);
			}
			if (id == m_currentList)
			{
				RECT check = box;
				check.left = box.right - Px(28);
				::SelectObject(dc, m_icons);
				::DrawTextW(dc, L"\uE73E", -1, &check, flags | DT_CENTER);
				box.right = check.left;
			}
			if (!t.glyph.empty())
			{
				RECT icon = box;
				if (!t.compact) icon.right = icon.left + Px(35);
				::SelectObject(dc, t.glyph[0] >= 0xE000 ? m_icons : font);
				::DrawTextW(dc, t.glyph.c_str(), -1, &icon, flags | DT_CENTER);
			}
			if (!t.compact)
			{
				box.left += Px(t.glyph.empty() && m_kind != ID_MD_TABLE ? 12 : 37);
				box.right -= Px(8);
				::SelectObject(dc, heading ? font : static_cast<HFONT>(m_style.body));
				::DrawTextW(dc, t.name.c_str(), -1, &box, flags | DT_LEFT | DT_END_ELLIPSIS);
			}
			::RestoreDC(dc, saved);
			return TRUE;
		}
	};
}
