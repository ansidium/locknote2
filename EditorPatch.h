// LockNote 2 — one reversible change in RichEdit UTF-16 offsets. GPL-2.0-or-later.
#pragma once
#include <string>

namespace LockNote
{
	struct EditorPatch
	{
		long start, end;
		std::wstring text;
		long selectionStart, selectionEnd;
	};
}
