[CmdletBinding()]
param(
    [string]$RcPath = "",
    [switch]$PassThru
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

$languageIds = @{
    "LANG_GERMAN, SUBLANG_GERMAN" = [uint16]0x0407
    "LANG_ENGLISH, SUBLANG_ENGLISH_US" = [uint16]0x0409
    "LANG_FRENCH, SUBLANG_FRENCH" = [uint16]0x040c
    "LANG_DUTCH, SUBLANG_DUTCH" = [uint16]0x0413
    "LANG_SPANISH, SUBLANG_SPANISH_MODERN" = [uint16]0x0c0a
    "LANG_ITALIAN, SUBLANG_DEFAULT" = [uint16]0x0410
    "LANG_PORTUGUESE, SUBLANG_PORTUGUESE" = [uint16]0x0816
    "LANG_POLISH, SUBLANG_DEFAULT" = [uint16]0x0415
    "LANG_SWEDISH, SUBLANG_SWEDISH" = [uint16]0x041d
    "LANG_RUSSIAN, SUBLANG_DEFAULT" = [uint16]0x0419
}

$ids = @{}
foreach ($line in [IO.File]::ReadLines((Join-Path $repoRoot "resource.h"))) {
    if ($line -match '^\s*#define\s+(IDS_\w+)\s+(\d+)\b') {
        $ids.Add($Matches[1], [int]$Matches[2])
    }
}
if (-not $ids.Count) { throw "No string IDs found in resource.h" }

# Group every STRINGTABLE under its LANGUAGE directive, regardless of table order.
$errors = [Collections.Generic.List[string]]::new()
$blocks = @{}
$entries = $null
$lines = [regex]::Split($text, "\r\n|\n|\r")
for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match '^\s*LANGUAGE\s+(LANG_\w+)\s*,\s*(SUBLANG_\w+)\s*$') {
        $directive = "$($Matches[1]), $($Matches[2])"
        $entries = $null
        if ($directive -eq "LANG_NEUTRAL, SUBLANG_NEUTRAL") { continue }
        if (-not $languageIds.ContainsKey($directive)) {
            $errors.Add("No language id mapping for '$directive' at line $($i + 1).")
            continue
        }
        if (-not $blocks.ContainsKey($directive)) { $blocks[$directive] = @{} }
        $entries = $blocks[$directive]
    }
    elseif ($null -ne $entries -and $lines[$i] -match '^\s*(IDS_\w+)\s+"(.*)"\s*$') {
        $name, $value = $Matches[1], $Matches[2]
        if (-not $ids.ContainsKey($name)) { $errors.Add("Unknown $name at line $($i + 1).") }
        if ($entries.ContainsKey($name)) { $errors.Add("Duplicate $name in $directive at line $($i + 1).") }
        $entries[$name] = $value
        if ([string]::IsNullOrWhiteSpace($value) -or $value -match '\?{3,}|\uFFFD') {
            $errors.Add("Empty or corrupted $name in $directive at line $($i + 1).")
        }
    }
}

# Legal notices, product names and format-only strings may be shared verbatim.
$shared = @('IDS_COPYRIGHT', 'IDS_FIND_STATUS_COUNT')
$english = $blocks["LANG_ENGLISH, SUBLANG_ENGLISH_US"]
foreach ($directive in $languageIds.Keys) {
    if (-not $blocks.ContainsKey($directive)) {
        $errors.Add("Missing localized source block for $directive.")
        continue
    }
    $entries = $blocks[$directive]
    foreach ($name in $ids.Keys) {
        if (-not $entries.ContainsKey($name)) {
            $errors.Add("Missing $name in $directive.")
            continue
        }

        $value = $entries[$name]
        if ($directive -like 'LANG_RUSSIAN,*' -and $name -notin $shared -and $value -notmatch '\p{IsCyrillic}') {
            $errors.Add("Missing Cyrillic text in $name for $directive.")
        }
        if ($name -in @('IDS_CANT_CONVERT', 'IDS_ASK_CONVERT_FILES') -and
            ($value -notmatch '\.txt\b' -or $value -notmatch '\.md\b' -or $value -notmatch '\bEXE\b')) {
            $errors.Add("Missing .txt, .md or EXE in $name for $directive.")
        }
        if ($directive -like 'LANG_ENGLISH,*' -or $null -eq $english) { continue }

        $allowSame = $name -in $shared -or
            ($name -eq 'IDS_MENU_HELP' -and $directive -like 'LANG_DUTCH,*') -or
            ($name -eq 'IDS_PASSWORD' -and $directive -like 'LANG_ITALIAN,*')
        if (-not $allowSame -and $value -eq $english[$name]) {
            $errors.Add("$name still uses the English fallback in $directive.")
        }
        $formats = '%[a-zA-Z%]'
        if (([regex]::Matches($value, $formats) -join '') -cne ([regex]::Matches($english[$name], $formats) -join '')) {
            $errors.Add("Inconsistent format placeholders for $name in $directive.")
        }
    }
}

if ($errors.Count -gt 0) {
    throw "Resource text check failed:`n - $($errors -join "`n - ")"
}

if ($PassThru) {
    return [pscustomobject]@{ Ids = $ids; LanguageIds = $languageIds; Blocks = $blocks }
}
Write-Host "Resource text check passed ($($ids.Count) strings in $($blocks.Count) languages)."
