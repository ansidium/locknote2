[CmdletBinding()]
param(
    [string]$ExePath = "",
    [string]$RcPath = ""
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$resolvedExePath = if ([string]::IsNullOrWhiteSpace($ExePath)) {
    Join-Path $repoRoot "Release\LockNote2.exe"
}
elseif ([System.IO.Path]::IsPathRooted($ExePath)) {
    $ExePath
}
else {
    Join-Path $repoRoot $ExePath
}

if (-not (Test-Path -LiteralPath $resolvedExePath)) {
    throw "Executable not found: $resolvedExePath"
}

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

$version = (Get-Content (Join-Path $repoRoot "vcpkg.json") -Raw | ConvertFrom-Json).'version-string'
$info = (Get-Item -LiteralPath $resolvedExePath).VersionInfo
if ($info.FileVersion -ne "$version.0" -or $info.ProductVersion -ne "$version.0") {
    throw "File and product version must both match $version.0"
}

$nativeCode = @"
using System;
using System.Runtime.InteropServices;

public static class LockNote2CompiledResourceReader {
    private const uint LOAD_LIBRARY_AS_DATAFILE = 0x00000002;
    private const uint LOAD_LIBRARY_AS_IMAGE_RESOURCE = 0x00000020;
    private static readonly IntPtr RT_STRING = new IntPtr(6);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr LoadLibraryExW(string lpLibFileName, IntPtr hFile, uint dwFlags);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool FreeLibrary(IntPtr hModule);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr FindResourceExW(IntPtr hModule, IntPtr lpType, IntPtr lpName, ushort wLanguage);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr LoadResource(IntPtr hModule, IntPtr hResInfo);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr LockResource(IntPtr hResData);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern uint SizeofResource(IntPtr hModule, IntPtr hResInfo);

    public static string LoadString(string modulePath, int resourceId, ushort languageId) {
        IntPtr module = LoadLibraryExW(modulePath, IntPtr.Zero, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
        if (module == IntPtr.Zero) {
            throw new InvalidOperationException("LoadLibraryExW failed for " + modulePath);
        }

        try {
            int blockId = (resourceId / 16) + 1;
            int index = resourceId % 16;
            IntPtr resInfo = FindResourceExW(module, RT_STRING, new IntPtr(blockId), languageId);
            if (resInfo == IntPtr.Zero) {
                throw new InvalidOperationException("String block " + blockId + " for language 0x" + languageId.ToString("X4") + " was not found.");
            }

            IntPtr resData = LoadResource(module, resInfo);
            IntPtr data = LockResource(resData);
            uint size = SizeofResource(module, resInfo);
            if (data == IntPtr.Zero || size == 0) {
                throw new InvalidOperationException("String block " + blockId + " for language 0x" + languageId.ToString("X4") + " could not be loaded.");
            }

            int offset = 0;
            for (int i = 0; i < 16; i++) {
                if (offset + 2 > size) {
                    throw new InvalidOperationException("String block " + blockId + " ended unexpectedly.");
                }

                int length = Marshal.ReadInt16(data, offset);
                offset += 2;
                if (length < 0 || offset + (length * 2) > size) {
                    throw new InvalidOperationException("String block " + blockId + " contains an invalid string length.");
                }

                if (i == index) {
                    return length == 0 ? string.Empty : Marshal.PtrToStringUni(IntPtr.Add(data, offset), length);
                }
                offset += length * 2;
            }

            throw new InvalidOperationException("Resource id " + resourceId + " was not found in block " + blockId + ".");
        }
        finally {
            FreeLibrary(module);
        }
    }
}
"@

if (-not ([System.Management.Automation.PSTypeName]"LockNote2CompiledResourceReader").Type) {
    Add-Type -TypeDefinition $nativeCode
}

$ids = @{
    IDS_MENUITEM_FINDPREVIOUS = 237
    IDS_MENUITEM_REPLACE_PANEL = 238
    IDS_MENU_THEME = 239
    IDS_THEME_SYSTEM = 240
    IDS_THEME_LIGHT = 241
    IDS_THEME_DARK = 242
    IDS_MENU_ENCRYPTION = 243
    IDS_ENCRYPTION_MODERN = 244
    IDS_ENCRYPTION_COMPATIBILITY = 245
    IDS_FIND_MATCH_CASE = 246
    IDS_FIND_WRAP = 247
    IDS_FIND_REPLACE = 248
    IDS_FIND_REPLACE_ALL = 249
    IDS_FIND_CUE = 250
    IDS_REPLACE_CUE = 251
    IDS_FIND_TOGGLE_REPLACE_TOOLTIP = 252
    IDS_FIND_NEXT_TOOLTIP = 253
    IDS_FIND_PREVIOUS_TOOLTIP = 254
    IDS_FIND_OPTIONS_TOOLTIP = 255
    IDS_FIND_CLOSE_TOOLTIP = 256
    IDS_FIND_INPUT_TOOLTIP = 257
    IDS_REPLACE_INPUT_TOOLTIP = 258
    IDS_PASSWORD_SHOW = 260
    IDS_PASSWORD_CAPS_LOCK = 261
    IDS_PASSWORD_READY = 262
    IDS_COMMAND_PALETTE_TITLE = 263
    IDS_COMMAND_PALETTE_CUE = 264
    IDS_COMMAND_PALETTE_NO_RESULTS = 265
    IDS_FIND_STATUS_NO_MATCHES = 266
    IDS_FIND_STATUS_COUNT = 267
    IDS_OPEN_DOCUMENT = 268
    IDS_SAVE_DOCUMENT = 269
    IDS_SAVE_FAILED = 270
    IDS_OPEN_FAILED = 271
    IDS_DOCUMENT_CHANGED = 272
    IDS_EXPORT_PLAINTEXT = 273
    IDS_PASSWORD_HIDE = 274
    IDS_ABOUT_FORK = 275
}

$errors = New-Object System.Collections.Generic.List[string]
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

function Convert-ResourceStringLiteral {
    param([Parameter(Mandatory = $true)][string]$Value)

    $builder = [System.Text.StringBuilder]::new()
    for ($i = 0; $i -lt $Value.Length; $i++) {
        $char = $Value[$i]
        if ($char -ne '\' -or $i + 1 -ge $Value.Length) {
            [void]$builder.Append($char)
            continue
        }

        $i++
        switch ($Value[$i]) {
            't' { [void]$builder.Append("`t") }
            'n' { [void]$builder.Append("`n") }
            'r' { [void]$builder.Append("`r") }
            '"' { [void]$builder.Append('"') }
            '\' { [void]$builder.Append('\') }
            default {
                [void]$builder.Append('\')
                [void]$builder.Append($Value[$i])
            }
        }
    }

    return $builder.ToString()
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
    throw "Could not find localized string blocks in $resolvedRcPath"
}

$seenDirectives = @{}
for ($blockIndex = 0; $blockIndex -lt $languageIndexes.Count; $blockIndex++) {
    $blockStart = $languageIndexes[$blockIndex]
    $blockEnd = if ($blockIndex + 1 -lt $languageIndexes.Count) {
        $languageIndexes[$blockIndex + 1] - 1
    }
    else {
        $lines.Count - 1
    }

    $languageName = ""
    if ($lines[$blockStart] -match '^\s*IDS_MENU_LANGUAGE\s+"(?<value>.*)"\s*$') {
        $languageName = $Matches["value"]
    }

    $languageDirective = ""
    for ($j = $blockStart; $j -ge 0; $j--) {
        if ($lines[$j] -match '^\s*LANGUAGE\s+(?<value>.+?)\s*$') {
            $languageDirective = $Matches["value"]
            break
        }
    }

    if (-not $languageIds.ContainsKey($languageDirective)) {
        $errors.Add("No compiled-resource language id mapping for '$languageDirective' at line $($blockStart + 1).")
        continue
    }
    $seenDirectives[$languageDirective] = $true
    $languageId = $languageIds[$languageDirective]

    $entries = @{}
    for ($i = $blockStart; $i -le $blockEnd; $i++) {
        foreach ($id in $ids.Keys) {
            if ($lines[$i] -match "^\s*$id\s+`"(?<value>.*)`"\s*$") {
                $entries[$id] = @{
                    Line = $i + 1
                    Value = (Convert-ResourceStringLiteral -Value $Matches["value"])
                }
            }
        }
    }

    foreach ($name in $ids.Keys) {
        if (-not $entries.ContainsKey($name)) {
            $errors.Add("$languageName block is missing source resource string: $name")
            continue
        }

        $expected = [string]$entries[$name].Value
        $actual = [LockNote2CompiledResourceReader]::LoadString($resolvedExePath, $ids[$name], $languageId)
        if ($actual -ne $expected) {
            $errors.Add("$name in $languageName expected '$expected', got '$actual'")
        }
        if ($actual -match '\?{3,}' -or $actual.Contains([char]0xFFFD)) {
            $errors.Add("$name in $languageName contains corrupted text in compiled resources: '$actual'")
        }
        if ($expected -match '\p{IsCyrillic}' -and $actual -notmatch '\p{IsCyrillic}') {
            $errors.Add("$name in $languageName lost Cyrillic text in compiled resources: '$actual'")
        }
    }
}

foreach ($directive in $languageIds.Keys) {
    if (-not $seenDirectives.ContainsKey($directive)) {
        $errors.Add("Missing localized source block for $directive")
    }
}

if ($errors.Count -gt 0) {
    throw "Compiled resource check failed:`n - $($errors -join "`n - ")"
}

Write-Host "Compiled resource check passed."
