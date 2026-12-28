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

$version = (Get-Content (Join-Path $repoRoot "vcpkg.json") -Raw | ConvertFrom-Json).'version-string'
$assembly = [xml](Get-Content (Join-Path $repoRoot "res/locknote.exe.manifest") -Raw)
if ($assembly.assembly.assemblyIdentity.version -ne "$version.0") {
    throw "Application manifest version must match $version.0"
}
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

$resources = & "$PSScriptRoot\check-resource-text.ps1" -RcPath $RcPath -PassThru
$errors = [Collections.Generic.List[string]]::new()
foreach ($directive in $resources.LanguageIds.Keys) {
    $languageId = $resources.LanguageIds[$directive]
    $entries = $resources.Blocks[$directive]
    foreach ($name in $resources.Ids.Keys) {
        $expected = Convert-ResourceStringLiteral -Value $entries[$name]
        $actual = [LockNote2CompiledResourceReader]::LoadString($resolvedExePath, $resources.Ids[$name], $languageId)
        if (-not [string]::Equals($actual, $expected, [StringComparison]::Ordinal)) {
            $errors.Add("$name in $directive differs from the UTF-8 resource script.")
        }
    }
}

if ($errors.Count -gt 0) {
    throw "Compiled resource check failed:`n - $($errors -join "`n - ")"
}

Write-Host "Compiled resource check passed."
