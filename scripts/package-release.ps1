#requires -Version 7.0
[CmdletBinding()]
param(
    [ValidatePattern('^\d+\.\d+\.\d+$')]
    [string]$Version,
    [string]$OutputDir = 'artifacts/release'
)

$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Packaging requires Windows for native resource and signature checks.' }
$root = Split-Path -Parent $PSScriptRoot
$manifest = Get-Content -LiteralPath (Join-Path $root 'vcpkg.json') -Raw | ConvertFrom-Json
if (-not $Version) { $Version = $manifest.'version-string' }
if ($Version -ne $manifest.'version-string') { throw 'Version must match vcpkg.json.' }
$OutputDir = [IO.Path]::GetFullPath($OutputDir, $root)

# Map as data. Never launch either candidate to check for saved notes.
if (-not ('LockNote.ReleaseResources' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;

namespace LockNote {
    public static class ReleaseResources {
        private const uint AsDataFile = 0x02;
        private const int TypeNotFound = 1813, NameNotFound = 1814;
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        private static extern IntPtr LoadLibraryExW(string path, IntPtr reserved, uint flags);
        [DllImport("kernel32.dll")]
        private static extern bool FreeLibrary(IntPtr module);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        private static extern IntPtr FindResourceW(IntPtr module, string name, string type);
        [DllImport("kernel32.dll")]
        private static extern uint SizeofResource(IntPtr module, IntPtr resource);
        [DllImport("kernel32.dll")]
        private static extern IntPtr LoadResource(IntPtr module, IntPtr resource);
        [DllImport("kernel32.dll")]
        private static extern IntPtr LockResource(IntPtr data);
        private delegate bool LanguageCallback(IntPtr module, IntPtr type, IntPtr name, ushort language, IntPtr arg);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
        private static extern bool EnumResourceLanguagesW(IntPtr module, string type, string name, LanguageCallback callback, IntPtr arg);

        public static bool IsBlank(string path) {
            IntPtr module = LoadLibraryExW(path, IntPtr.Zero, AsDataFile);
            if (module == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error());
            try {
                IntPtr resource = FindResourceW(module, "CONTENT", "PAYLOAD");
                if (resource == IntPtr.Zero) {
                    int error = Marshal.GetLastWin32Error();
                    if (error == TypeNotFound || error == NameNotFound) return true;
                    throw new Win32Exception(error);
                }
                // WriteNoteResources stores a reset note as one NUL byte, language neutral.
                // Reject any additional language that could hide a second payload.
                if (SizeofResource(module, resource) != 1) return false;
                IntPtr data = LockResource(LoadResource(module, resource));
                return data != IntPtr.Zero && Marshal.ReadByte(data) == 0 &&
                    EnumResourceLanguagesW(module, "PAYLOAD", "CONTENT",
                        (m, t, n, language, arg) => language == 0, IntPtr.Zero);
            } finally { FreeLibrary(module); }
        }
    }
}
'@
}

function Read-ReleaseExecutable([string]$Path, [string]$Machine) {
    # Keep a read lock from validation through the snapshot used for packaging.
    $stream = [IO.File]::OpenRead($Path)
    try {
        $pe = [Reflection.PortableExecutable.PEReader]::new($stream, [Reflection.PortableExecutable.PEStreamOptions]::LeaveOpen)
        try {
            $headers = $pe.PEHeaders
            if ($headers.CoffHeader.Machine.ToString() -ne $Machine -or $headers.PEHeader.Subsystem.ToString() -ne 'WindowsGui') {
                throw "Expected a $Machine Windows GUI executable at $Path"
            }
            $certs = $headers.PEHeader.CertificateTableDirectory
            if ($certs.Size -or $certs.RelativeVirtualAddress -or (Get-AuthenticodeSignature -LiteralPath $Path).Status -ne 'NotSigned') {
                throw "Expected an unsigned executable at $Path"
            }
        } finally { $pe.Dispose() }

        $info = [Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
        if ($info.IsDebug -or $info.OriginalFilename -ne 'LockNote2.exe' -or
            $info.FileVersion -ne "$Version.0" -or $info.ProductVersion -ne "$Version.0" -or
            $info.FileVersionRaw.ToString() -ne "$Version.0" -or $info.ProductVersionRaw.ToString() -ne "$Version.0") {
            throw "Expected LockNote2 Release $Version.0 at $Path"
        }
        if (-not [LockNote.ReleaseResources]::IsBlank($Path)) {
            throw "Refusing to distribute a saved note or malformed PAYLOAD/CONTENT resource in $Path"
        }
        return ,([IO.File]::ReadAllBytes($Path))
    } finally { $stream.Dispose() }
}

function Read-ThirdPartyNotices([string]$Arch) {
    $triplet = "$Arch-windows-static"
    $install = Join-Path $root "vcpkg_installed/$triplet"
    $share = Join-Path $install "$triplet/share"
    if (-not (Test-Path -LiteralPath $share -PathType Container)) { $share = Join-Path $install 'share' }
    $packages = [ordered]@{ wtl = 'Windows Template Library (WTL)'; cryptopp = 'Crypto++'; md4c = 'MD4C' }
    $sections = foreach ($port in $packages.Keys) {
        $file = Join-Path $share "$port/copyright"
        if (-not [IO.File]::Exists($file)) { throw "Missing $port license. Restore vcpkg dependencies for $triplet before packaging." }
        $license = [IO.File]::ReadAllText($file)
        if ([string]::IsNullOrWhiteSpace($license)) { throw "Empty license for $port ($Arch)." }
        $packages[$port] + "`n`n" + $license.TrimEnd()
    }
    return ,([Text.Encoding]::UTF8.GetBytes(($sections -join "`n`n`n") + "`n"))
}

function New-PortableZip([System.Collections.IDictionary]$Files) {
    $buffer = [IO.MemoryStream]::new()
    try {
        $zip = [IO.Compression.ZipArchive]::new($buffer, [IO.Compression.ZipArchiveMode]::Create, $true)
        try {
            foreach ($name in $Files.Keys) {
                $entry = $zip.CreateEntry($name, [IO.Compression.CompressionLevel]::Optimal)
                $entry.LastWriteTime = [DateTimeOffset]::new(1980, 1, 1, 0, 0, 0, [TimeSpan]::Zero)
                $entry.ExternalAttributes = 0
                $output = $entry.Open()
                try { $output.Write($Files[$name], 0, $Files[$name].Length) }
                finally { $output.Dispose() }
            }
        } finally { $zip.Dispose() }
        return ,$buffer.ToArray()
    } finally { $buffer.Dispose() }
}

# Validate all inputs before replacing any output. Never zip an entire build directory.
$license = [IO.File]::ReadAllBytes((Join-Path $root 'LICENSE.txt'))
if (-not $license.Length) { throw 'LICENSE.txt is empty.' }
$archives = [ordered]@{}
foreach ($arch in 'x64', 'x86') {
    $path = if ($arch -eq 'x64') { 'x64/Release/LockNote2.exe' } else { 'Release/LockNote2.exe' }
    $machine = if ($arch -eq 'x64') { 'Amd64' } else { 'I386' }
    $archives["LockNote-$Version-$arch.zip"] = New-PortableZip ([ordered]@{
        'LockNote2.exe' = Read-ReleaseExecutable (Join-Path $root $path) $machine
        'LICENSE.txt' = $license
        'THIRD-PARTY-NOTICES.txt' = Read-ThirdPartyNotices $arch
    })
}
[void][IO.Directory]::CreateDirectory($OutputDir)
$checksums = foreach ($name in $archives.Keys) {
    $path = Join-Path $OutputDir $name
    [IO.File]::WriteAllBytes($path, $archives[$name])
    (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() + "  $name"
}
[IO.File]::WriteAllLines((Join-Path $OutputDir 'SHA256SUMS.txt'), [string[]]$checksums)
$checksums
