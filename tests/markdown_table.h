// LockNote 2 — Markdown table editing contracts. GPL-2.0-or-later.
#pragma once

#include "../MarkdownTable.h"

inline void TestMarkdownTables(int& failures)
{
	using namespace LockNote::MarkdownTable;
	const auto apply = [](std::wstring text, const LockNote::EditorPatch& patch)
	{
		return text.replace(patch.start, patch.end - patch.start, patch.text);
	};
	const auto value = [&](std::wstring text, const std::optional<LockNote::EditorPatch>& patch) {
		return patch ? apply(std::move(text), *patch).substr(patch->selectionStart,
			patch->selectionEnd - patch->selectionStart) : L"missing";
	};

	const auto inserted = Edit(L"before\rafter", 7, 7, Command::Insert, 2, 3);
	Expect(inserted && apply(L"before\rafter", *inserted) ==
		L"before\r|     |     |     |\r| --- | --- | --- |\r|     |     |     |\rafter" &&
		inserted->selectionStart == 9 && inserted->selectionEnd == 9,
		"Table insertion preserves adjacent paragraphs and targets the first empty cell", failures);

	const std::wstring note = L"before\r| Stop | Time |\r| --- | --- |\r| Pier | 08:30 |\rafter";
	const auto first = static_cast<long>(note.find(L"Stop"));
	const auto last = static_cast<long>(note.find(L"08:30"));
	const auto pos = Locate(note, last, last);
	Expect(pos && pos->rows == 2 && pos->columns == 2 && pos->row == 1 && pos->column == 1 &&
		!Locate(note, 0, first) && !Locate(note, first, static_cast<long>(note.size())),
		"Table coordinates exclude the separator and reject crossing selections", failures);
	Expect(value(note, Edit(note, first, first, Command::Next)) == L"Time" &&
		value(note, Edit(note, first + 8, first + 8, Command::Next)) == L"Pier" &&
		value(note, Edit(note, last, last, Command::Previous)) == L"Pier" &&
		value(note, Edit(note, first, first, Command::Previous)) == L"Stop",
		"Tab and Shift+Tab select cell contents in row order, skipping the rule", failures);

	const auto appended = Edit(note, last, last, Command::Next);
	const auto next = appended ? Locate(apply(note, *appended), appended->selectionStart, appended->selectionEnd) : std::nullopt;
	Expect(next && next->row == 2 && next->column == 0 && next->rows == 3 &&
		appended->selectionStart == appended->selectionEnd && apply(note, *appended).ends_with(L"\rafter"),
		"Tab from the last cell appends exactly one new row", failures);

	const auto row = Edit(note, last, last, Command::SelectRow);
	const auto all = Edit(note, last, last, Command::SelectTable);
	const auto remove = Edit(note, last, last, Command::DeleteTable);
	Expect(row && all && row->text.empty() && row->start == row->end && all->text.empty() &&
		value(note, row) == L"| Pier | 08:30 |" && value(note, all) == note.substr(7, note.size() - 13) &&
		remove && apply(note, *remove) == L"before\r\rafter",
		"Selection leaves text intact and table deletion never removes surrounding paragraphs", failures);

	const auto normalized = Edit(note, first + 1, first + 3, Command::Format);
	Expect(normalized && value(note, normalized) == L"to" &&
		normalized->text == L"| Stop | Time  |\r| ---- | ----- |\r| Pier | 08:30 |",
		"Formatting aligns the source and preserves partial UTF-16 selections", failures);
	if (normalized)
	{
		const auto canonical = apply(note, *normalized);
		const auto skip = Edit(canonical, first, first, Command::Next);
		Expect(skip && skip->start == skip->end && skip->text.empty() && value(canonical, skip) == L"Time",
			"Navigation without source changes needs no undo entry", failures);
		for (auto action : {Command::RowAbove, Command::RowBelow, Command::ColumnLeft, Command::ColumnRight})
		{
			const auto caret = static_cast<long>(canonical.find(L"08:30"));
			const auto edit = Edit(canonical, caret, caret, action);
			const bool isRow = action == Command::RowAbove || action == Command::RowBelow;
			bool restored = false;
			if (edit)
			{
				const auto text = apply(canonical, *edit);
				const auto p = Locate(text, edit->selectionStart, edit->selectionEnd);
				const auto undo = Edit(text, edit->selectionStart, edit->selectionEnd,
					isRow ? Command::DeleteRow : Command::DeleteColumn);
				restored = p && p->rows == (isRow ? 3u : 2u) && p->columns == (isRow ? 2u : 3u) &&
					p->row == (action == Command::RowBelow ? 2u : 1u) &&
					p->column == (action == Command::ColumnRight ? 2u : 1u) &&
					undo && apply(text, *undo) == canonical;
			}
			Expect(restored, "Insert and remove a neighboring table row or column losslessly", failures);
		}
	}

	const std::wstring escaped = L"A\\|B | 海 | 👩‍💻\r:--- | :---: | ---:\ra\\\\| | e\u0301";
	const auto pipe = Locate(escaped, 2, 2);
	const auto aligned = Edit(escaped, 1, 1, Command::Format);
	Expect(pipe && pipe->columns == 3 && pipe->column == 0 && aligned &&
		aligned->text.find(L"A\\|B") != std::wstring::npos && aligned->text.find(L"👩‍💻") != std::wstring::npos &&
		aligned->text.find(L"a\\\\  |") != std::wstring::npos && aligned->text.find(L"e\u0301") != std::wstring::npos &&
		Detail::Width(L"e\u0301海👩‍💻") == 5,
		"Optional outer pipes, escapes, empty cells and Unicode clusters survive formatting", failures);

	const auto left = Edit(note, first, first, Command::AlignLeft);
	const auto center = Edit(note, first, first, Command::AlignCenter);
	const auto right = Edit(note, first, first, Command::AlignRight);
	Expect(left && center && right && left->text.find(L"| :--- |") != std::wstring::npos &&
		center->text.find(L"| :---: |") != std::wstring::npos && right->text.find(L"| ---: |") != std::wstring::npos,
		"Column alignment produces portable Markdown delimiters", failures);

	const std::wstring fenced = L"````md\r```\r| h |\r| --- |\r````\r| h |\r| --- |";
	const auto outside = static_cast<long>(fenced.rfind(L"h"));
	const std::wstring single = L"| h |\r| --- |";
	Expect(!Locate(fenced, 12, 12) && Locate(fenced, outside, outside) && !Edit(fenced, 12, 12, Command::Insert) &&
		!Locate(L"~~~\r| A |\r| --- |", 6, 6) && !Locate(L"    | A |\r    | --- |", 6, 6) &&
		!Locate(L"- ~~~\r| A |\r| --- |\r~~~", 8, 8) &&
		!Edit(L"| a | b |\r| --- | --- |\r| a | b | c |", 2, 2, Command::DeleteColumn) &&
		!Edit(single, 2, 2, Command::DeleteColumn) && !Edit(single, 2, 2, Command::DeleteRow) &&
		!Edit(single, 2, 2, Command::Insert) && !Edit(note, -1, 0, Command::Insert) &&
		!Edit(L"🌊", 1, 1, Command::Insert) && !Edit(L"", 0, 0, Command::Insert, SIZE_MAX, 2),
		"Literal code, malformed rows, invalid boundaries and impossible dimensions are left alone", failures);

	const auto quoted = single + L"\r> Keep this | quote";
	const auto erase = Edit(quoted, 2, 2, Command::DeleteTable);
	Expect(erase && apply(quoted, *erase) == L"\r> Keep this | quote",
		"A following block quote with a pipe is outside the table", failures);

	const auto wide = Edit(L"", 0, 0, Command::Insert, 1, Detail::MaxCells);
	Expect(wide && Locate(wide->text, 2, 2) && !Edit(wide->text, 2, 2, Command::ColumnRight),
		"The largest supported table is still editable and cannot grow past the cell limit", failures);
	const auto onlySelection = [](const std::optional<LockNote::EditorPatch>& patch, long start, long end) {
		return patch && patch->start == patch->end && patch->text.empty() &&
			patch->selectionStart == start && patch->selectionEnd == end;
	};
	if (wide)
	{
		auto full = wide->text;
		const auto at = static_cast<long>(full.find(L'\r')) - 3;
		full[at] = L'X';
		Expect(onlySelection(Edit(full, at, at + 1, Command::Next), at, at + 1),
			"Tab at the cell limit consumes the key without overwriting the last selected value", failures);
	}

	std::wstring expanded = L"| " + std::wstring(65536, L'x') + L" |\r| --- |";
	for (int i = 0; i < 32; ++i) expanded += L"\r| a |";
	Expect(!Edit(expanded, 2, 2, Command::Format),
		"Source padding expansion is bounded before materializing the table", failures);
	const auto second = static_cast<long>(expanded.find(L'a'));
	const auto tail = static_cast<long>(expanded.rfind(L'a'));
	Expect(onlySelection(Edit(expanded, 2, 3, Command::Next), second, second + 1) &&
		onlySelection(Edit(expanded, second, second + 1, Command::Previous), 2, 2 + 65536) &&
		onlySelection(Edit(expanded, tail, tail + 1, Command::Next), tail, tail + 1),
		"Tab navigates the original source without a replacement when alignment would exceed the limit", failures);

	std::wstring fullNote = L"| A | B |\r| --- | --- |\r";
	fullNote.resize(LockNote::Markdown::MaxChars, L'x');
	Expect(onlySelection(Edit(fullNote, 2, 3, Command::Next), 6, 7) &&
		onlySelection(Edit(fullNote, 6, 7, Command::Next), 6, 7),
		"The document budget also counts text outside the table before allocating padding", failures);
}
