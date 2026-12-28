// LockNote 2 — Markdown source offsets. GPL-2.0-or-later.
#pragma once

#include "../MarkdownRanges.h"

inline void TestMarkdownRanges(int& failures)
{
	using namespace LockNote::Markdown;
	std::vector<Range> ranges;
	const auto has = [&](Kind kind, int start, int end, int level = 0)
	{
		return std::any_of(ranges.begin(), ranges.end(), [&](const Range& r)
		{
			return r.kind == kind && r.start == start && r.end == end && r.level == level;
		});
	};
	const auto count = [&](Kind kind)
	{
		return std::count_if(ranges.begin(), ranges.end(), [=](const Range& r) { return r.kind == kind; });
	};

	constexpr std::wstring_view heading = L"## Море 🌊\r***да***";
	Expect(Parse(heading, ranges) && has(Kind::Heading, 3, 10, 2) && has(Kind::Marker, 0, 3) &&
		has(Kind::Bold, 14, 16) && has(Kind::Italic, 14, 16) &&
		has(Kind::Marker, 11, 12) && has(Kind::Marker, 12, 14) &&
		has(Kind::Marker, 16, 18) && has(Kind::Marker, 18, 19),
		"Markdown uses UTF-16 offsets across emoji, CR and nested emphasis", failures);

	Expect(Parse(L"__B__ _i_ ~~gone~~ ==hot==", ranges) && has(Kind::Bold, 2, 3) &&
		has(Kind::Italic, 7, 8) && has(Kind::Strike, 12, 16) &&
		has(Kind::Highlight, 21, 24) && count(Kind::Marker) == 8,
		"Markdown exposes inline styles separately from the eight delimiters", failures);

	Expect(Parse(L"\\*plain\\* `**x**`", ranges) && has(Kind::Code, 11, 16) &&
		has(Kind::Marker, 10, 11) && has(Kind::Marker, 16, 17) && ranges.size() == 3,
		"Markdown preserves escapes and literal code", failures);

	Expect(Parse(L"`` `x` ``", ranges) && has(Kind::Code, 3, 6) &&
		has(Kind::Marker, 0, 3) && has(Kind::Marker, 6, 9),
		"Markdown padded code delimiters keep literal inner backticks", failures);

	constexpr std::wstring_view blocks = L"> Цитата\r\r- [x] Да\r- [ ] Нет\r\r1. List";
	Expect(Parse(blocks, ranges) && has(Kind::Quote, 2, 8) && has(Kind::List, 10, 11) &&
		has(Kind::CheckedTask, 12, 15) && has(Kind::Task, 21, 24) &&
		has(Kind::List, 30, 32) && count(Kind::List) == 3 && !count(Kind::Marker),
		"Markdown keeps quote, list and checkbox text selectable", failures);

	Expect(Parse(L"[site](a(b)) [[Лист]] [[карта|тут]]", ranges) &&
		has(Kind::Link, 1, 5) && has(Kind::Marker, 5, 12) &&
		has(Kind::WikiLink, 15, 19) && has(Kind::WikiLink, 30, 33) &&
		has(Kind::Marker, 22, 30) && count(Kind::Marker) == 6,
		"Markdown links and wiki aliases reference source labels only", failures);

	Expect(Parse(L"![offline](file:///unused)", ranges) && has(Kind::Link, 2, 9) &&
		has(Kind::Marker, 0, 2) && has(Kind::Marker, 9, 26) && ranges.size() == 3,
		"Markdown presents only the image alt text outside the active line", failures);
	Expect(Parse(L"🌊 ![Карта](https://example.invalid/a(b))", ranges) && has(Kind::Link, 5, 10) &&
		has(Kind::Marker, 3, 5) && has(Kind::Marker, 10, 41),
		"Markdown image offsets preserve emoji and balanced destination parentheses", failures);

	std::wstring links;
	const auto pair = L"[x](a(b)) ![p](file:///" + std::wstring(256, L'a') + L") ";
	for (int i = 0; i < 1024; ++i) links += pair;
	Expect(Parse(links, ranges) && count(Kind::Link) == 2048 && count(Kind::Marker) == 4096 &&
		has(Kind::Marker, static_cast<int>(links.size() - pair.size()), static_cast<int>(links.size() - pair.size() + 1)),
		"Markdown covers every link and image on one long line", failures);

	Expect(Parse(L"~~~cpp\r**a**\r~~~\r# H", ranges) && has(Kind::CodeBlock, 7, 12) &&
		has(Kind::Marker, 0, 6) && has(Kind::Marker, 13, 16) &&
		has(Kind::Heading, 19, 20, 1) && !count(Kind::Bold),
		"Markdown code fences preserve literal text and line boundaries", failures);

	Expect(Parse(L"**unfinished [link]( <img src='local'>", ranges) && ranges.empty(),
		"Markdown incomplete syntax and HTML stay literal", failures);

	std::wstring repeated;
	for (size_t i = 0; i < MaxRanges / 3 + 1; ++i) repeated += L"*x* ";
	Expect(!Parse(repeated, ranges) && ranges.empty(), "Markdown range limit clears incomplete output", failures);
	Expect(!Parse(std::wstring(MaxChars + 1, L'x'), ranges) && ranges.empty(),
		"Markdown skips oversized input", failures);
	const std::wstring incomplete(1, static_cast<wchar_t>(0xD800));
	Expect(!Parse(incomplete, ranges) && ranges.empty(),
		"Markdown does not move offsets across an incomplete UTF-16 pair", failures);
	Expect(Parse(L"*a*", ranges) && !ranges.empty() && Parse({}, ranges) && ranges.empty(),
		"Markdown clears stale formatting for empty input", failures);
}
