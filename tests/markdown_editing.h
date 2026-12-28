// LockNote 2 — Markdown line edits, selections and caret placement. GPL-2.0-or-later.
#pragma once

#include "../MarkdownEditing.h"

inline void TestMarkdownEditing(int& failures)
{
	using namespace LockNote::MarkdownEditing;
	// One bar marks the caret, two mark the selected source. Check the entire
	// document after each replacement, including the text outside its range.
	const auto check = [&](Action action, std::wstring before, const std::wstring& expected, const char* name)
	{
		const auto first = before.find(L'|');
		before.erase(first, 1);
		const auto end = before.find(L'|');
		if (end != std::wstring::npos) before.erase(end, 1);
		const auto last = end == std::wstring::npos ? first : end;
		const auto patch = Edit(before, static_cast<long>(first), static_cast<long>(last), action);
		bool ok = patch && patch->start >= 0 && patch->end >= patch->start &&
			static_cast<size_t>(patch->end) <= before.size();
		if (ok)
		{
			before.replace(patch->start, patch->end - patch->start, patch->text);
			ok = patch->selectionStart >= 0 && patch->selectionEnd >= patch->selectionStart &&
				static_cast<size_t>(patch->selectionEnd) <= before.size();
			if (ok)
			{
				if (patch->selectionStart != patch->selectionEnd) before.insert(patch->selectionEnd, L"|");
				before.insert(patch->selectionStart, L"|");
			}
		}
		Expect(ok && before == expected, name, failures);
	};

	check(Action::Enter, L"- Water|", L"- Water\r- |", "Enter continues a bullet");
	check(Action::Enter, L"- Water\r- |", L"- Water\r|", "Enter exits on an empty item");
	check(Action::Enter, L"  + 🌊| карта", L"  + 🌊\r  + | карта", "Split at a UTF-16 caret and keep indentation");
	check(Action::Enter, L"* one|XX|two", L"* one\r* |two", "Enter replaces just the selected text");
	check(Action::Enter, L"9. Nine|", L"9. Nine\r10. |", "Numbered list advances across a digit boundary");
	check(Action::Enter, L"\t009) Nine|", L"\t009) Nine\r\t010) |", "Keep padded numbers and closing parenthesis");
	check(Action::Enter, L"  - [X] Done|", L"  - [X] Done\r  - [ ] |", "A continued task starts unchecked");
	check(Action::Enter, L"9) [x] Done|", L"9) [x] Done\r10) [ ] |", "Continue ordered tasks without copying the check");
	check(Action::Enter, L"\t* [ ] |", L"|", "A second Enter exits an indented task");
	check(Action::Indent, L"- A\r|+ B\r1. C\r|* D", L"- A\r|    + B\r    1. C\r|* D",
		"Tab indents selected items except a final unselected line");
	check(Action::Outdent, L"|    - A\r\t- B\r  1. C|", L"|- A\r- B\r1. C|", "Outdent spaces, tabs and short indentation");
	check(Action::Indent, L"- A\r- B|", L"- A\r    - B|", "Tab indents the current item");
	check(Action::Outdent, L"- A\r    - B|", L"- A\r- B|", "Shift+Tab reverses the indent");
	check(Action::Outdent, L" \t\t- B|", L"\t- B|", "Outdent only one stop in mixed indentation");
	check(Action::Bullet, L"1. A\r2. B|", L"1. A\r- B|", "Switch only the current numbered item to a bullet");
	check(Action::Number, L"|A\r- B\r\r* C|\rD", L"|1. A\r2. B\r\r3. C|\rD", "Number selected nonempty lines");
	check(Action::Task, L"|- [x] A\r- B|", L"|- [x] A\r- [ ] B|", "Task conversion preserves existing checks");
	check(Action::Task, L"|- [X] A\r- [ ] B|", L"|A\rB|", "Repeated list command removes the selected markers");
	check(Action::Task, L"|", L"- [ ] |", "Start a checklist on an empty line");
	check(Action::H1, L"## Tra|il", L"# Tra|il", "Change heading level without moving the caret in the title");
	check(Action::H6, L"|# A\rB|", L"|###### A\r###### B|", "Set heading level on several lines");
	check(Action::Paragraph, L"### Heading|", L"Heading|", "Reset a heading to ordinary text");
	check(Action::H2, L"#tag|", L"## #tag|", "A hash inside a word is text");
	check(Action::Bullet, L"|A\r```cpp\r- Code\r```\rB|", L"|- A\r```cpp\r- Code\r```\r- B|",
		"A selection spanning fenced code keeps the delimiters and code intact");
	check(Action::Enter, L"~~~\r1. Code\r~~~\r- A|", L"~~~\r1. Code\r~~~\r- A\r- |", "Continue after a closed code fence");

	const auto skip = [](std::wstring_view text, Action action)
	{
		const auto end = static_cast<long>(text.size());
		return !Edit(text, end, end, action);
	};
	Expect(skip(L"Text", Action::Enter) && skip(L"123.45", Action::Enter) && skip(L"- - -", Action::Enter) &&
		skip(L"---", Action::Enter) && skip(L"999999999. Item", Action::Enter) &&
		skip(L"body", Action::Indent) && skip(L"- Top", Action::Outdent) && !Edit(L"- Item", 1, 1, Action::Enter),
		"Leave ordinary input, thematic breaks, top-level outdent and invalid splits to the editor", failures);
	Expect(skip(L"````md\r```\r1. A", Action::Enter) && skip(L"~~~cpp\r* A", Action::Indent) &&
		skip(L"```\rtext", Action::H3) && skip(L"- ```cpp\r  - A", Action::Enter) &&
		skip(L"```\r> ```\r- A", Action::Enter),
		"Never autoformat inside unclosed, nested or longer fences", failures);
	Expect(!Edit(L"ok", -1, 2, Action::H1) && !Edit(L"ok", 1, 0, Action::Task) &&
		!Edit(L"ok", 1, 3, Action::Bullet), "Reject out-of-range editor offsets", failures);
}
