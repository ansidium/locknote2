[CmdletBinding()]
param(
    [string]$RcPath = ""
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$resolvedRcPath = if ([string]::IsNullOrWhiteSpace($RcPath)) {
    Join-Path $repoRoot "locknote.rc"
}
elseif ([System.IO.Path]::IsPathRooted($RcPath)) {
    $RcPath
}
else {
    Join-Path $repoRoot $RcPath
}

if (-not (Test-Path -LiteralPath $resolvedRcPath)) {
    throw "Resource script not found: $resolvedRcPath"
}

$bytes = [System.IO.File]::ReadAllBytes($resolvedRcPath)
$utf8 = [System.Text.UTF8Encoding]::new($false, $true)
try {
    $text = $utf8.GetString($bytes)
}
catch {
    throw "Resource script is not valid UTF-8: $resolvedRcPath"
}

$lines = [regex]::Split($text, "\r\n|\n|\r")
$languageIndexes = New-Object System.Collections.Generic.List[int]
for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match '^\s*IDS_MENU_LANGUAGE\s+') {
        $languageIndexes.Add($i)
    }
}

if ($languageIndexes.Count -eq 0) {
    throw "Could not find IDS_MENU_LANGUAGE in $resolvedRcPath"
}

$russianBlockStart = $languageIndexes[$languageIndexes.Count - 1]
$russianBlockEnd = $lines.Count - 1
for ($i = $russianBlockStart + 1; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match '^\s*IDS_MENU_HELP\s+') {
        $russianBlockEnd = $i
        break
    }
}

$requiredRussianIds = @(
    "IDS_MENUITEM_FINDPREVIOUS",
    "IDS_MENUITEM_REPLACE_PANEL",
    "IDS_MENU_THEME",
    "IDS_THEME_SYSTEM",
    "IDS_THEME_LIGHT",
    "IDS_THEME_DARK",
    "IDS_MENU_ENCRYPTION",
    "IDS_ENCRYPTION_MODERN",
    "IDS_ENCRYPTION_COMPATIBILITY",
    "IDS_FIND_MATCH_CASE",
    "IDS_FIND_WRAP",
    "IDS_FIND_REPLACE",
    "IDS_FIND_REPLACE_ALL",
    "IDS_FIND_CUE",
    "IDS_REPLACE_CUE",
    "IDS_FIND_TOGGLE_REPLACE_TOOLTIP",
    "IDS_FIND_NEXT_TOOLTIP",
    "IDS_FIND_PREVIOUS_TOOLTIP",
    "IDS_FIND_OPTIONS_TOOLTIP",
    "IDS_FIND_CLOSE_TOOLTIP",
    "IDS_FIND_INPUT_TOOLTIP",
    "IDS_REPLACE_INPUT_TOOLTIP",
    "IDS_PASSWORD_SHOW",
    "IDS_PASSWORD_CAPS_LOCK",
    "IDS_PASSWORD_READY",
    "IDS_COMMAND_PALETTE_TITLE",
    "IDS_COMMAND_PALETTE_CUE",
    "IDS_COMMAND_PALETTE_NO_RESULTS",
    "IDS_FIND_STATUS_NO_MATCHES",
    "IDS_OPEN_DOCUMENT",
    "IDS_SAVE_DOCUMENT",
    "IDS_SAVE_FAILED",
    "IDS_OPEN_FAILED",
    "IDS_DOCUMENT_CHANGED",
    "IDS_EXPORT_PLAINTEXT",
    "IDS_PASSWORD_HIDE",
    "IDS_ABOUT_FORK",
    "IDS_FIND_STATUS_COUNT"
)

$russianBlockLines = @{}
for ($i = $russianBlockStart; $i -le $russianBlockEnd; $i++) {
    foreach ($id in $requiredRussianIds) {
        if ($lines[$i] -match "^\s*$id\s+`"(?<value>.*)`"\s*$") {
            $russianBlockLines[$id] = @{
                Line = $i + 1
                Value = $Matches["value"]
            }
        }
    }
}

$errors = New-Object System.Collections.Generic.List[string]
$languageBlocks = New-Object System.Collections.Generic.List[object]
for ($blockIndex = 0; $blockIndex -lt $languageIndexes.Count; $blockIndex++) {
    $blockStart = $languageIndexes[$blockIndex]
    $blockEnd = if ($blockIndex + 1 -lt $languageIndexes.Count) {
        $languageIndexes[$blockIndex + 1] - 1
    }
    else {
        $lines.Count - 1
    }

    if ($lines[$blockStart] -notmatch '^\s*IDS_MENU_LANGUAGE\s+"(?<value>.*)"\s*$') {
        $errors.Add("Could not parse IDS_MENU_LANGUAGE at line $($blockStart + 1)")
        continue
    }
    $languageName = $Matches["value"]
    $languageDirective = ""
    for ($j = $blockStart; $j -ge 0; $j--) {
        if ($lines[$j] -match '^\s*LANGUAGE\s+(?<value>.+?)\s*$') {
            $languageDirective = $Matches["value"]
            break
        }
    }

    $blockEntries = @{}
    for ($i = $blockStart; $i -le $blockEnd; $i++) {
        foreach ($id in $requiredRussianIds) {
            if ($lines[$i] -match "^\s*$id\s+`"(?<value>.*)`"\s*$") {
                $blockEntries[$id] = @{
                    Line = $i + 1
                    Value = $Matches["value"]
                }
            }
        }
    }

    $languageBlocks.Add([pscustomobject]@{
        Name = $languageName
        Directive = $languageDirective
        StartLine = $blockStart + 1
        Entries = $blockEntries
    })
}

$englishBlock = $languageBlocks | Where-Object { $_.Directive -match 'LANG_ENGLISH' } | Select-Object -First 1
if ($null -eq $englishBlock) {
    $errors.Add("Could not find English resource block.")
}

$allowedEnglishMatches = @{
    "LANG_GERMAN, SUBLANG_GERMAN|IDS_FIND_STATUS_COUNT" = $true
    "LANG_FRENCH, SUBLANG_FRENCH|IDS_FIND_STATUS_COUNT" = $true
    "LANG_DUTCH, SUBLANG_DUTCH|IDS_FIND_STATUS_COUNT" = $true
    "LANG_SPANISH, SUBLANG_SPANISH_MODERN|IDS_FIND_STATUS_COUNT" = $true
    "LANG_ITALIAN, SUBLANG_DEFAULT|IDS_FIND_STATUS_COUNT" = $true
    "LANG_PORTUGUESE, SUBLANG_PORTUGUESE|IDS_FIND_STATUS_COUNT" = $true
    "LANG_POLISH, SUBLANG_DEFAULT|IDS_FIND_STATUS_COUNT" = $true
    "LANG_SWEDISH, SUBLANG_SWEDISH|IDS_FIND_STATUS_COUNT" = $true
    "LANG_RUSSIAN, SUBLANG_DEFAULT|IDS_FIND_STATUS_COUNT" = $true
}
foreach ($block in $languageBlocks) {
    foreach ($id in $requiredRussianIds) {
        if (-not $block.Entries.ContainsKey($id)) {
            $errors.Add("$($block.Name) block is missing resource string: $id")
            continue
        }

        $entry = $block.Entries[$id]
        $value = [string]$entry.Value
        if ([string]::IsNullOrWhiteSpace($value)) {
            $errors.Add("$id at line $($entry.Line) is empty in $($block.Name) block.")
        }
        if ($value -match '\?{3,}' -or $value.Contains([char]0xFFFD)) {
            $errors.Add("$id at line $($entry.Line) contains corrupted text in $($block.Name) block: $value")
        }
        if ($null -ne $englishBlock -and $block.Directive -notmatch 'LANG_ENGLISH' -and $englishBlock.Entries.ContainsKey($id)) {
            $englishValue = [string]$englishBlock.Entries[$id].Value
            $allowKey = "$($block.Directive)|$id"
            if ($value -eq $englishValue -and -not $allowedEnglishMatches.ContainsKey($allowKey)) {
                $errors.Add("$id at line $($entry.Line) still uses the English fallback in $($block.Name) block: $value")
            }
        }
    }
}

foreach ($id in $requiredRussianIds) {
    if (-not $russianBlockLines.ContainsKey($id)) {
        $errors.Add("Missing Russian resource string: $id")
        continue
    }

    $entry = $russianBlockLines[$id]
    $value = [string]$entry.Value
    if ($value -match '\?{3,}') {
        $errors.Add("$id at line $($entry.Line) contains a question-mark mojibake run: $value")
    }
    if ($value.Contains([char]0xFFFD)) {
        $errors.Add("$id at line $($entry.Line) contains Unicode replacement characters: $value")
    }
    if ($id -ne "IDS_FIND_STATUS_COUNT" -and $value -notmatch '\p{IsCyrillic}') {
        $errors.Add("$id at line $($entry.Line) does not contain Cyrillic text: $value")
    }
}

foreach ($id in $requiredRussianIds) {
    foreach ($line in $lines) {
        if ($line -match "^\s*$id\s+`"(?<value>.*)`"\s*$") {
            $value = [string]$Matches["value"]
            if ($value -match '\?{3,}' -or $value.Contains([char]0xFFFD)) {
                $errors.Add("$id has corrupted text outside the Russian block: $value")
            }
        }
    }
}

if ($errors.Count -gt 0) {
    throw "Resource text check failed:`n - $($errors -join "`n - ")"
}

Write-Host "Resource text check passed."
