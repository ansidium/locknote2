[CmdletBinding()]
param(
    [string]$ExePath = "",
    [string]$OutputDir = "",
    [switch]$SkipBuild,
    [switch]$SkipRoundtrip,
    [switch]$AllowPartial,
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release",
    [ValidateSet("Win32", "x64")]
    [string]$Platform = "Win32",
    [int]$TimeoutMs = 15000
)

$ErrorActionPreference = "Stop"

Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms

$nativeCode = @"
using System;
using System.Runtime.InteropServices;
using System.Text;

public static class LockNote2FunctionalSmokeNative {
    public delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);

    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left; public int Top; public int Right; public int Bottom; }

    [StructLayout(LayoutKind.Sequential)]
    public struct GUITHREADINFO {
        public uint Size, Flags;
        public IntPtr Active, Focus, Capture, MenuOwner, MoveSize, Caret;
        public RECT CaretRect;
    }

    [DllImport("user32.dll")] public static extern bool GetGUIThreadInfo(uint threadId, ref GUITHREADINFO info);
    [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr hWndParent, EnumWindowsProc lpEnumFunc, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc lpEnumFunc, IntPtr lParam);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint lpdwProcessId);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr hWnd, IntPtr hWndInsertAfter, int X, int Y, int cx, int cy, uint uFlags);
    [DllImport("dwmapi.dll")] public static extern int DwmFlush();
    [DllImport("dwmapi.dll")] public static extern int DwmGetWindowAttribute(IntPtr hwnd, int attribute, out RECT rect, int size);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdcBlt, uint nFlags);
    [DllImport("user32.dll")] public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr dpiContext);
    [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr hDlg, int nIDDlgItem);
    [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr hWnd);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassNameW(IntPtr hWnd, StringBuilder lpClassName, int nMaxCount);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr hWnd, StringBuilder lpString, int nMaxCount);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowTextLengthW(IntPtr hWnd);
    [DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW")] public static extern IntPtr GetWindowLongPtrW(IntPtr hWnd, int nIndex);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr hWnd, uint msg, IntPtr wParam, string lParam);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr hWnd, uint msg, IntPtr wParam, StringBuilder lParam);
    [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] public static extern short GetKeyState(int nVirtKey);
    [DllImport("user32.dll")] public static extern IntPtr GetNextDlgTabItem(IntPtr hDlg, IntPtr hCtl, bool bPrevious);

    public const int SW_RESTORE = 9;
    public const uint SWP_NOZORDER = 0x0004;
    public const uint SWP_NOACTIVATE = 0x0010;
    public const uint WM_SETTEXT = 0x000C;
    public const uint WM_GETTEXT = 0x000D;
    public const uint WM_COMMAND = 0x0111;
    public const uint WM_CLOSE = 0x0010;
    public const uint WM_KEYDOWN = 0x0100;
    public const uint WM_KEYUP = 0x0101;
    public const uint WM_CANCELMODE = 0x001F;
    public const uint WM_MOUSEMOVE = 0x0200;
    public const uint WM_LBUTTONDOWN = 0x0201;
    public const uint WM_LBUTTONUP = 0x0202;
    public const uint WM_MOUSELEAVE = 0x02A3;
    public const uint LB_GETCOUNT = 0x018B;
    public const uint LB_GETCURSEL = 0x0188;
    public const uint BM_GETSTATE = 0x00F2;
    public const int BST_PUSHED = 4;
    public const int BST_HOT = 0x0200;
    public const uint EM_GETSEL = 0x00B0;
    public const uint EM_GETPASSWORDCHAR = 0x00D2;
    public const uint BM_SETCHECK = 0x00F1;
    public const uint BM_GETCHECK = 0x00F0;
    public const int BST_CHECKED = 1;
    public const int BST_UNCHECKED = 0;
    public const int VK_CAPITAL = 0x14;
    public const int GWL_STYLE = -16;
    public const int BS_TYPEMASK = 0x0000000F;
    public const int BS_CHECKBOX = 0x00000002;
    public const int BS_AUTOCHECKBOX = 0x00000003;
    public static readonly IntPtr DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = new IntPtr(-4);

    // Read only data resources from the roundtrip EXE. Write only to a separate disposable copy.
    private delegate bool LanguageCallback(IntPtr module, IntPtr type, IntPtr name, ushort language, IntPtr arg);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] private static extern IntPtr LoadLibraryExW(string path, IntPtr file, uint flags);
    [DllImport("kernel32.dll")] private static extern bool FreeLibrary(IntPtr module);
    [DllImport("kernel32.dll")] private static extern bool EnumResourceLanguagesW(IntPtr module, IntPtr type, IntPtr name, LanguageCallback callback, IntPtr arg);
    [DllImport("kernel32.dll")] private static extern IntPtr FindResourceExW(IntPtr module, IntPtr type, IntPtr name, ushort language);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] private static extern IntPtr FindResourceW(IntPtr module, string name, string type);
    [DllImport("kernel32.dll")] private static extern uint SizeofResource(IntPtr module, IntPtr resource);
    [DllImport("kernel32.dll")] private static extern IntPtr LoadResource(IntPtr module, IntPtr resource);
    [DllImport("kernel32.dll")] private static extern IntPtr LockResource(IntPtr data);
    [DllImport("version.dll", CharSet = CharSet.Unicode)] private static extern bool VerQueryValueW(IntPtr data, string key, out IntPtr value, out uint size);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] private static extern IntPtr BeginUpdateResourceW(string path, bool deleteExisting);
    [DllImport("kernel32.dll")] private static extern bool UpdateResourceW(IntPtr update, IntPtr type, IntPtr name, ushort language, byte[] data, uint size);
    [DllImport("kernel32.dll")] private static extern bool EndUpdateResourceW(IntPtr update, bool discard);

    public static bool StampPreviousVersion(string source, string copy, Version previous) {
        IntPtr image = LoadLibraryExW(source, IntPtr.Zero, 2); // LOAD_LIBRARY_AS_DATAFILE
        if (image == IntPtr.Zero) return false;
        try {
            IntPtr update = BeginUpdateResourceW(copy, false);
            if (update == IntPtr.Zero) return false;
            bool ok = false;
            try {
                ok = EnumResourceLanguagesW(image, (IntPtr)16, (IntPtr)1, (module, type, name, lang, arg) => {
                    IntPtr res = FindResourceExW(module, type, name, lang);
                    uint size = SizeofResource(module, res);
                    IntPtr data = LockResource(LoadResource(module, res)), info;
                    uint length;
                    if (data == IntPtr.Zero || !VerQueryValueW(data, "\\", out info, out length) ||
                        length != 52 || (uint)Marshal.ReadInt32(info) != 0xFEEF04BD) return false;
                    long offset = info.ToInt64() - data.ToInt64();
                    if (offset < 0 || offset + length > size) return false;
                    byte[] bytes = new byte[size];
                    Marshal.Copy(data, bytes, 0, bytes.Length);
                    // File and product versions in VS_FIXEDFILEINFO, leaving all localized strings intact.
                    int ms = (previous.Major << 16) | previous.Minor, ls = (previous.Build << 16) | previous.Revision;
                    Buffer.BlockCopy(new int[] { ms, ls, ms, ls }, 0, bytes, (int)offset + 8, 16);
                    return UpdateResourceW(update, type, name, lang, bytes, size);
                }, IntPtr.Zero);
            } finally { ok = EndUpdateResourceW(update, !ok) && ok; }
            return ok;
        } finally { FreeLibrary(image); }
    }

    private static string ReadPayload(string path) {
        IntPtr image = LoadLibraryExW(path, IntPtr.Zero, 2);
        if (image == IntPtr.Zero) return null;
        try {
            IntPtr res = FindResourceW(image, "CONTENT", "PAYLOAD");
            IntPtr data = LockResource(LoadResource(image, res));
            int size = checked((int)SizeofResource(image, res));
            return data == IntPtr.Zero || size < 2 ? null : Marshal.PtrToStringAnsi(data, size);
        } finally { FreeLibrary(image); }
    }

    public static bool SamePayload(string source, string target) {
        string payload = ReadPayload(source);
        return payload != null && payload == ReadPayload(target);
    }
}
"@

if (-not ("LockNote2FunctionalSmokeNative" -as [type])) {
    Add-Type -TypeDefinition $nativeCode -ReferencedAssemblies "System.dll"
}

$Ids = @{
    IDOK = 1
    IDCANCEL = 2
    IDYES = 6
    IDNO = 7
    IDC_PASSWORD2 = 1000
    IDC_PASSWORD1 = 1002
    IDC_INFOTEXT = 1003
    IDC_VISIT_WEBSITE = 1006
    IDC_PASSWORD_SHOW = 1008
    IDC_PASSWORD_STATUS = 1009
    IDC_PASSWORD_CAPS = 1010
    IDC_PASSWORD_SHOW2 = 1015
    IDC_UPGRADE_TARGET = 1017
    IDC_UPGRADE_INFO = 1018
    IDC_UPGRADE_BACKUP = 1019
    IDC_COMMAND_PALETTE_SEARCH = 1011
    IDC_COMMAND_PALETTE_LIST = 1012
    IDC_COMMAND_PALETTE_STATUS = 1013
    ID_FILE_SAVE = 57603
    ID_FILE_UPGRADE = 32807
    ID_NOTE_REDO = 32808
    ID_NOTE_GOTO = 32809
    ID_NOTE_DATE = 32810
    ID_NOTE_WRAP = 32811
    ID_NOTE_ZOOM_IN = 32812
    ID_NOTE_ZOOM_RESET = 32814
    IDC_SETTINGS_THEME = 1024
    IDC_SETTINGS_LIGHT = 1025
    IDC_SETTINGS_DARK = 1026
    IDC_SETTINGS_SYSTEM = 1027
    IDC_SETTINGS_FONT = 1028
    IDC_SETTINGS_FACE = 1029
    IDC_SETTINGS_SIZE = 1030
    IDC_SETTINGS_PREVIEW = 1031
    IDC_SETTINGS_WRAP = 1032
    IDC_SETTINGS_TOOLBAR = 1033
    ID_NOTE_SETTINGS = 32816
    ID_MD_BAR = 32817
    ID_MD_HEADINGS = 32818
    ID_MD_LISTS = 32819
    ID_MD_TABLE = 32820
    ID_MD_DELETE = 32821
    ID_MD_INDENT = 32822
    ID_MD_OUTDENT = 32823
    ID_MD_PARAGRAPH = 32824
    ID_MD_H1 = 32825
    ID_MD_H2 = 32826
    ID_MD_BULLET = 32831
    ID_MD_NUMBER = 32832
    ID_MD_TASK = 32833
    ID_MD_ROW_ABOVE = 32834
    ID_MD_ROW_BELOW = 32835
    ID_MD_DELETE_ROW = 32836
    ID_MD_COLUMN_LEFT = 32837
    ID_MD_COLUMN_RIGHT = 32838
    ID_MD_DELETE_COLUMN = 32839
    ID_MD_SELECT_ROW = 32840
    ID_MD_SELECT_TABLE = 32841
    ID_MD_ALIGN_LEFT = 32842
    ID_MD_ALIGN_CENTER = 32843
    ID_MD_ALIGN_RIGHT = 32844
    ID_MD_FORMAT_TABLE = 32845
    ID_MD_DELETE_TABLE = 32846
    ID_MD_GRID_FIRST = 32847
    ID_MD_GRID_LAST = 32871
    IDC_FORMAT_BAR = 1050
    IDC_NOTE_MESSAGE = 1020
    IDC_GOTO_LINE = 1021
    IDC_GOTO_ERROR = 1023
    ID_EDIT_UNDO = 0xE12B
    ID_EDIT_FIND = 57636
    ID_EDIT_FINDNEXT = 32780
    ID_EDIT_FINDPREVIOUS = 32801
    ID_EDIT_REPLACE_PANEL = 32802
    ID_VIEW_COMMAND_PALETTE = 32803
    ID_MARKDOWN_BOLD = 32805
    ID_MARKDOWN_ITALIC = 32806
    ID_MARKDOWN_STRIKE = 32815
    IDC_NOTE_EDITOR = 1016
    ID_THEME_LIGHT = 32799
    ID_THEME_DARK = 32800
    FindPanelToggleButton = 0xE920
    FindPanelFindEdit = 0xE921
    FindPanelFindNextButton = 0xE922
    FindPanelFindPrevButton = 0xE923
    FindPanelOptionsButton = 0xE924
    FindPanelCloseButton = 0xE925
    FindPanelReplaceEdit = 0xE926
    FindPanelReplaceButton = 0xE927
    FindPanelReplaceAllButton = 0xE928
    FindPanelMatchCaseButton = 0xE92B
    FindPanelWrapButton = 0xE92C
    FindPanelStatus = 1014
}

function Resolve-RepoPath {
    param([string]$PathValue, [string]$DefaultRelative)

    $repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
    $value = if ([string]::IsNullOrWhiteSpace($PathValue)) { $DefaultRelative } else { $PathValue }
    if ([System.IO.Path]::IsPathRooted($value)) {
        return $value
    }
    return Join-Path $repoRoot $value
}

function Wait-Until {
    param(
        [Parameter(Mandatory = $true)][scriptblock]$Condition,
        [int]$Timeout = $TimeoutMs,
        [int]$PollMs = 100
    )

    $deadline = (Get-Date).AddMilliseconds($Timeout)
    do {
        $value = & $Condition
        if ($value) {
            return $value
        }
        Start-Sleep -Milliseconds $PollMs
    } while ((Get-Date) -lt $deadline)
    return $null
}

function Get-WindowClassName {
    param([IntPtr]$Hwnd)
    if ($Hwnd -eq [IntPtr]::Zero) { return "" }
    $builder = New-Object System.Text.StringBuilder 256
    [void][LockNote2FunctionalSmokeNative]::GetClassNameW($Hwnd, $builder, $builder.Capacity)
    return $builder.ToString()
}

function Get-WindowTextValue {
    param([IntPtr]$Hwnd)
    if ($Hwnd -eq [IntPtr]::Zero) { return "" }
    $length = [LockNote2FunctionalSmokeNative]::GetWindowTextLengthW($Hwnd)
    $builder = New-Object System.Text.StringBuilder ([Math]::Max(1024, $length + 1))
    [void][LockNote2FunctionalSmokeNative]::GetWindowTextW($Hwnd, $builder, $builder.Capacity)
    return $builder.ToString()
}

function Set-WindowTextValue {
    param([IntPtr]$Hwnd, [string]$Text)
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($Hwnd, [LockNote2FunctionalSmokeNative]::WM_SETTEXT, [IntPtr]::Zero, $Text)
    Start-Sleep -Milliseconds 180
}

function Send-Command {
    param([IntPtr]$Hwnd, [int]$CommandId)
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($Hwnd, [LockNote2FunctionalSmokeNative]::WM_COMMAND, [IntPtr]$CommandId, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 220
}

function Invoke-WithPerMonitorDpiContext {
    param([scriptblock]$ScriptBlock)

    $oldContext = [IntPtr]::Zero
    try {
        $oldContext = [LockNote2FunctionalSmokeNative]::SetThreadDpiAwarenessContext(
            [LockNote2FunctionalSmokeNative]::DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)
    }
    catch {}

    try {
        return & $ScriptBlock
    }
    finally {
        if ($oldContext -ne [IntPtr]::Zero) {
            try {
                [void][LockNote2FunctionalSmokeNative]::SetThreadDpiAwarenessContext($oldContext)
            }
            catch {}
        }
    }
}

function Post-Command {
    param([IntPtr]$Hwnd, [int]$CommandId)
    [void][LockNote2FunctionalSmokeNative]::PostMessageW($Hwnd, [LockNote2FunctionalSmokeNative]::WM_COMMAND, [IntPtr]$CommandId, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 220
}

function Get-ChildById {
    param([IntPtr]$ParentHwnd, [int]$Id)
    $direct = [LockNote2FunctionalSmokeNative]::GetDlgItem($ParentHwnd, $Id)
    if ($direct -ne [IntPtr]::Zero) {
        return $direct
    }

    $script:ln2FoundChildById = [IntPtr]::Zero
    [LockNote2FunctionalSmokeNative]::EnumChildWindows($ParentHwnd, {
        param($childHwnd, $lParam)
        if ([LockNote2FunctionalSmokeNative]::GetDlgCtrlID($childHwnd) -eq $Id) {
            $script:ln2FoundChildById = $childHwnd
            return $false
        }
        return $true
    }, [IntPtr]::Zero) | Out-Null

    return $script:ln2FoundChildById
}

function Get-ProcessMainWindow {
    param([System.Diagnostics.Process]$Process)
    # Windows may expose input method overlays before the editor.
    $script:frame = [IntPtr]::Zero
    [void][LockNote2FunctionalSmokeNative]::EnumWindows({
        param($hwnd, $lParam)
        [uint32]$owner = 0
        [void][LockNote2FunctionalSmokeNative]::GetWindowThreadProcessId($hwnd, [ref]$owner)
        if ($owner -eq $Process.Id -and [LockNote2FunctionalSmokeNative]::IsWindowVisible($hwnd) -and
            [LockNote2FunctionalSmokeNative]::GetDlgItem($hwnd, $Ids.IDC_NOTE_EDITOR) -ne [IntPtr]::Zero) {
            $script:frame = $hwnd
            return $false
        }
        return $true
    }, [IntPtr]::Zero)
    return $script:frame
}

function Wait-MainWindow {
    param([System.Diagnostics.Process]$Process, [int]$Timeout = $TimeoutMs)
    return Wait-Until -Timeout $Timeout -Condition {
        $hwnd = Get-ProcessMainWindow -Process $Process
        if ($hwnd -ne [IntPtr]::Zero) { $hwnd } else { $null }
    }
}

function Prepare-Window {
    param([IntPtr]$Hwnd)
    [LockNote2FunctionalSmokeNative]::ShowWindow($Hwnd, [LockNote2FunctionalSmokeNative]::SW_RESTORE) | Out-Null
    [LockNote2FunctionalSmokeNative]::SetWindowPos(
        $Hwnd,
        [IntPtr]::Zero,
        80,
        80,
        1120,
        760,
        [LockNote2FunctionalSmokeNative]::SWP_NOZORDER -bor [LockNote2FunctionalSmokeNative]::SWP_NOACTIVATE) | Out-Null
    [LockNote2FunctionalSmokeNative]::SetForegroundWindow($Hwnd) | Out-Null
    Start-Sleep -Milliseconds 300
}

function Save-WindowShot {
    param([IntPtr]$Hwnd, [string]$Path)
    Invoke-WithPerMonitorDpiContext {
        [LockNote2FunctionalSmokeNative+RECT]$rect = New-Object LockNote2FunctionalSmokeNative+RECT
        [LockNote2FunctionalSmokeNative]::GetWindowRect($Hwnd, [ref]$rect) | Out-Null
        $width = $rect.Right - $rect.Left
        $height = $rect.Bottom - $rect.Top
        if ($width -le 1 -or $height -le 1) { return }

        $bitmap = New-Object System.Drawing.Bitmap($width, $height, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
        $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
        $hdc = $graphics.GetHdc()
        [void][LockNote2FunctionalSmokeNative]::PrintWindow($Hwnd, $hdc, 2)
        $graphics.ReleaseHdc($hdc)
        $graphics.Dispose()
        # Exclude the invisible DWM resize border from the capture.
        $frame = New-Object LockNote2FunctionalSmokeNative+RECT
        if ([LockNote2FunctionalSmokeNative]::DwmGetWindowAttribute($Hwnd, 9, [ref]$frame, 16) -eq 0 -and
            $frame.Left -ge $rect.Left -and $frame.Top -ge $rect.Top -and $frame.Right -le $rect.Right -and
            $frame.Bottom -le $rect.Bottom -and $frame.Right -gt $frame.Left -and $frame.Bottom -gt $frame.Top) {
            $bounds = [Drawing.Rectangle]::FromLTRB(($frame.Left-$rect.Left), ($frame.Top-$rect.Top),
                ($frame.Right-$rect.Left), ($frame.Bottom-$rect.Top))
            $visibleBitmap = $bitmap.Clone($bounds, $bitmap.PixelFormat)
            $bitmap.Dispose()
            $bitmap = $visibleBitmap
        }
        $bitmap.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
        $bitmap.Dispose()
    }
}

function Get-WindowRectValue {
    param([IntPtr]$Hwnd)
    return Invoke-WithPerMonitorDpiContext {
        [LockNote2FunctionalSmokeNative+RECT]$rect = New-Object LockNote2FunctionalSmokeNative+RECT
        [LockNote2FunctionalSmokeNative]::GetWindowRect($Hwnd, [ref]$rect) | Out-Null
        return $rect
    }
}

function Format-RectValue {
    param($Rect)
    return "{0},{1},{2},{3}" -f $Rect.Left, $Rect.Top, $Rect.Right, $Rect.Bottom
}

function Get-DpiScaledPx {
    param([IntPtr]$Hwnd, [int]$Value)
    $dpi = 96
    try {
        $dpi = [int][LockNote2FunctionalSmokeNative]::GetDpiForWindow($Hwnd)
    }
    catch {}
    if ($dpi -le 0) { $dpi = 96 }
    return [Math]::Max(1, [int][Math]::Ceiling(($Value * $dpi) / 96.0))
}

function Get-WindowDiagnostics {
    param([IntPtr]$RootHwnd, [int]$ProcessId)

    $items = New-Object System.Collections.Generic.List[object]
    $appendWindow = {
        param([IntPtr]$hwnd, [string]$scope)
        [uint32]$ownerProcessId = 0
        [void][LockNote2FunctionalSmokeNative]::GetWindowThreadProcessId($hwnd, [ref]$ownerProcessId)
        if ($ProcessId -ne 0 -and $ownerProcessId -ne [uint32]$ProcessId) { return }

        [LockNote2FunctionalSmokeNative+RECT]$rect = New-Object LockNote2FunctionalSmokeNative+RECT
        [void][LockNote2FunctionalSmokeNative]::GetWindowRect($hwnd, [ref]$rect)
        $items.Add([ordered]@{
            scope = $scope
            hwnd = ("0x{0:X}" -f $hwnd.ToInt64())
            id = [LockNote2FunctionalSmokeNative]::GetDlgCtrlID($hwnd)
            class = Get-WindowClassName -Hwnd $hwnd
            text = if ($scope -eq "root") { Get-WindowTextValue -Hwnd $hwnd } else { "[redacted]" }
            visible = [LockNote2FunctionalSmokeNative]::IsWindowVisible($hwnd)
            rect = @($rect.Left, $rect.Top, $rect.Right, $rect.Bottom)
        })
    }

    if ($RootHwnd -ne [IntPtr]::Zero) {
        & $appendWindow $RootHwnd "root"
        [LockNote2FunctionalSmokeNative]::EnumChildWindows($RootHwnd, {
            param($childHwnd, $lParam)
            & $appendWindow $childHwnd "child"
            return $true
        }, [IntPtr]::Zero) | Out-Null
    }

    if ($ProcessId -ne 0) {
        [LockNote2FunctionalSmokeNative]::EnumWindows({
            param($topHwnd, $lParam)
            & $appendWindow $topHwnd "top"
            return $true
        }, [IntPtr]::Zero) | Out-Null
    }

    return $items
}

function Write-Diagnostics {
    param(
        [string]$Path,
        [IntPtr]$RootHwnd,
        [int]$ProcessId,
        [hashtable]$Extra = @{}
    )
    $payload = [ordered]@{
        timestamp = (Get-Date).ToString("o")
        extra = $Extra
        windows = @(Get-WindowDiagnostics -RootHwnd $RootHwnd -ProcessId $ProcessId)
    }
    $payload | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Path -Encoding UTF8
}

function Get-EditText {
    param([IntPtr]$EditHwnd)
    $length = [LockNote2FunctionalSmokeNative]::SendMessageW($EditHwnd, 0x000E, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
    # RichEdit may count one newline character but return two via WM_GETTEXT.
    $builder = New-Object System.Text.StringBuilder (2 * $length + 2)
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($EditHwnd, [LockNote2FunctionalSmokeNative]::WM_GETTEXT, [IntPtr]$builder.Capacity, $builder)
    return $builder.ToString()
}

function Set-EditorContent {
    param([IntPtr]$Hwnd, [string]$Text)
    # Multiline EDIT does not send EN_CHANGE for WM_SETTEXT. Exercise typing/paste behavior.
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($Hwnd, 0x00B1, [IntPtr]::Zero, [IntPtr](-1))
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($Hwnd, 0x00C2, [IntPtr]1, $Text)
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($Hwnd, 0x00B1, [IntPtr]::Zero, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 180
}

function Resolve-EditorHandleAndSetText {
    param([IntPtr]$MainHwnd, [string]$Text)

    $editor = Get-ChildById $MainHwnd $Ids.IDC_NOTE_EDITOR
    Assert-True ($editor -ne [IntPtr]::Zero) "Missing note editor."
    Set-EditorContent $editor $Text
    return Resolve-EditorHandleByExpectedText $MainHwnd $Text
}

function Resolve-EditorHandleByExpectedText {
    param([IntPtr]$MainHwnd, [string]$ExpectedText)
    $editor = Get-ChildById $MainHwnd $Ids.IDC_NOTE_EDITOR
    Assert-True ($editor -ne [IntPtr]::Zero -and [string]::Equals((Get-EditText $editor), $ExpectedText, [StringComparison]::Ordinal)) "Unexpected editor contents."
    return $editor
}

function Get-SelectionRange {
    param([IntPtr]$EditHwnd)
    $startBytes = [System.BitConverter]::GetBytes([int]0)
    $endBytes = [System.BitConverter]::GetBytes([int]0)
    $startHandle = [Runtime.InteropServices.GCHandle]::Alloc($startBytes, [Runtime.InteropServices.GCHandleType]::Pinned)
    $endHandle = [Runtime.InteropServices.GCHandle]::Alloc($endBytes, [Runtime.InteropServices.GCHandleType]::Pinned)
    try {
        [void][LockNote2FunctionalSmokeNative]::SendMessageW(
            $EditHwnd,
            [LockNote2FunctionalSmokeNative]::EM_GETSEL,
            $startHandle.AddrOfPinnedObject(),
            $endHandle.AddrOfPinnedObject())
        return @(
            [System.BitConverter]::ToInt32($startBytes, 0),
            [System.BitConverter]::ToInt32($endBytes, 0)
        )
    }
    finally {
        $startHandle.Free()
        $endHandle.Free()
    }
}

function Assert-True {
    param([bool]$Condition, [string]$Message)
    if (-not $Condition) {
        throw $Message
    }
}

function Assert-UiTransition {
    param([scriptblock]$Condition, [string]$Message)
    Assert-True ([bool](Wait-Until -Condition $Condition -PollMs 25)) $Message
}

function Get-InputState {
    param([IntPtr]$Hwnd)
    [uint32]$owner = 0
    $thread = [LockNote2FunctionalSmokeNative]::GetWindowThreadProcessId($Hwnd, [ref]$owner)
    $info = New-Object LockNote2FunctionalSmokeNative+GUITHREADINFO
    $info.Size = [Runtime.InteropServices.Marshal]::SizeOf($info)
    Assert-True ($thread -ne 0 -and [LockNote2FunctionalSmokeNative]::GetGUIThreadInfo($thread, [ref]$info)) "Cannot query the target window's input state."
    return $info
}

function Get-ControlState {
    param([IntPtr]$Hwnd, [uint32]$Message)
    return [LockNote2FunctionalSmokeNative]::SendMessageW($Hwnd, $Message, [IntPtr]::Zero, [IntPtr]::Zero).ToInt64()
}

function Post-ControlKey {
    param([IntPtr]$Hwnd, [System.Windows.Forms.Keys]$Key, [switch]$Held)
    # Post to the focused control so the application's dialog and accelerator filters see the key.
    Assert-True ((Get-InputState $Hwnd).Focus -eq $Hwnd) "The intended control does not have focus for $Key."
    $native = [LockNote2FunctionalSmokeNative]
    $vk = [IntPtr][int]$Key
    Assert-True ($native::PostMessageW($Hwnd, $native::WM_KEYDOWN, $vk, [IntPtr]1)) "Cannot post $Key down."
    if ($Held) {
        # Bit 30 indicates that the key was already down on the previous message.
        Assert-True ($native::PostMessageW($Hwnd, $native::WM_KEYDOWN, $vk, [IntPtr]0x40000001)) "Cannot repeat $Key."
    }
    # Enter and Escape can destroy a modal dialog before key-up reaches its control.
    if ($native::IsWindow($Hwnd)) {
        $sent = $native::PostMessageW($Hwnd, $native::WM_KEYUP, $vk, [IntPtr]([int]0xC0000001))
        Assert-True ($sent -or -not $native::IsWindow($Hwnd)) "Cannot post $Key up."
    }
}

function Move-TabFocus {
    param([IntPtr]$Window, [IntPtr]$Target)
    for ($i = 0; $i -lt 10; $i++) {
        $focus = (Get-InputState $Window).Focus
        if ($focus -eq $Target) { return }
        Post-ControlKey $focus Tab
        Assert-UiTransition { (Get-InputState $Window).Focus -ne $focus } "Tab did not advance."
    }
    throw "Tab did not reach the requested control."
}

function Assert-HeldPointer {
    param([IntPtr]$Button, [string]$Name, [IntPtr]$Point, [bool]$Inside)
    $native = [LockNote2FunctionalSmokeNative]
    # Windows can queue a physical mouse move between the synthetic move and
    # BM_GETSTATE. Repeat only the movement, never the press or the capture.
    $timer = [Diagnostics.Stopwatch]::StartNew()
    do {
        [void]$native::SendMessageW($Button, $native::WM_MOUSEMOVE, [IntPtr]1, $Point) # MK_LBUTTON
        $state = Get-ControlState $Button $native::BM_GETSTATE
        Assert-True ((Get-InputState $Button).Capture -eq $Button) "$Name lost capture during drag."
        if ((($state -band $native::BST_PUSHED) -ne 0) -eq $Inside) { return }
        Start-Sleep -Milliseconds 16
    } while ($timer.ElapsedMilliseconds -lt 250)
    throw "$Name failed to track the held pointer (inside=$Inside, state=$state)."
}

function Test-ButtonGesture {
    param([IntPtr]$Button, [string]$Name, [switch]$HoverOnly)
    $native = [LockNote2FunctionalSmokeNative]
    Assert-True ($native::IsWindowVisible($Button) -and $native::IsWindowEnabled($Button)) "$Name is unavailable."
    # Measure and send coordinates in the same DPI context.
    Invoke-WithPerMonitorDpiContext {
        $bounds = Get-WindowRectValue $Button
        $center = [IntPtr]((($bounds.Bottom - $bounds.Top) -shr 1 -shl 16) -bor (($bounds.Right - $bounds.Left) -shr 1))
        $before = Get-InputState $Button
        $pressed = $native::BST_PUSHED
        $transient = $pressed -bor $native::BST_HOT
        # Synthetic hover may immediately receive a real WM_MOUSELEAVE. It must not move
        # focus or press the button, and leaving must always clear transient state.
        [void]$native::SendMessageW($Button, $native::WM_MOUSEMOVE, [IntPtr]::Zero, $center)
        Assert-True (((Get-InputState $Button).Focus -eq $before.Focus) -and
            ((Get-ControlState $Button $native::BM_GETSTATE) -band $pressed) -eq 0) "$Name stole focus or pressed on hover."
        [void]$native::SendMessageW($Button, $native::WM_MOUSELEAVE, [IntPtr]::Zero, [IntPtr]::Zero)
        Assert-True (((Get-ControlState $Button $native::BM_GETSTATE) -band $transient) -eq 0) "$Name stayed hot after mouse leave."
        if ($HoverOnly) { return }

        [void]$native::SendMessageW($Button, $native::WM_LBUTTONDOWN, [IntPtr]1, $center)
        try {
            $capture = (Get-InputState $Button).Capture
            Assert-True ($capture -eq $Button) "$Name did not capture input on press (expected $Button, got $capture)."
            Assert-HeldPointer $Button $Name $center $true
            Assert-HeldPointer $Button $Name ([IntPtr](-1)) $false
            Assert-HeldPointer $Button $Name $center $true
        }
        finally {
            # Releasing real capture via WM_CANCELMODE lets Windows deliver WM_CAPTURECHANGED.
            [void]$native::SendMessageW($Button, $native::WM_CANCELMODE, [IntPtr]::Zero, [IntPtr]::Zero)
            [void]$native::SendMessageW($Button, $native::WM_MOUSELEAVE, [IntPtr]::Zero, [IntPtr]::Zero)
        }
        Assert-True (((Get-InputState $Button).Capture -eq $before.Capture) -and
            ((Get-ControlState $Button $native::BM_GETSTATE) -band $transient) -eq 0) "$Name stayed pressed or captured after cancellation."
        [void]$native::SendMessageW($Button, $native::WM_LBUTTONUP, [IntPtr]::Zero, $center)
        Assert-True ($native::IsWindowVisible($Button) -and (Get-InputState $Button).Capture -eq $before.Capture -and
            ((Get-ControlState $Button $native::BM_GETSTATE) -band $pressed) -eq 0) "$Name disappeared or stayed pressed after releasing the cancelled click."
    }
}

function Save-InteractionShot {
    param([IntPtr]$Hwnd, [string]$Path)
    [void][LockNote2FunctionalSmokeNative]::DwmFlush()
    Save-WindowShot $Hwnd $Path
    Assert-True ([IO.File]::Exists($Path) -and (Get-Item -LiteralPath $Path).Length -gt 0) "Missing screenshot at $Path."
    $interactionShots.Add($Path)
}

function Assert-WindowInsideDialog {
    param(
        [IntPtr]$DialogHwnd,
        [IntPtr]$ChildHwnd,
        [string]$Name,
        [int]$Padding = 2
    )

    Assert-True ($ChildHwnd -ne [IntPtr]::Zero) "$Name was not found."
    $dialogRect = Get-WindowRectValue -Hwnd $DialogHwnd
    $childRect = Get-WindowRectValue -Hwnd $ChildHwnd
    $inside = $childRect.Left -ge ($dialogRect.Left + $Padding) -and
        $childRect.Top -ge ($dialogRect.Top + $Padding) -and
        $childRect.Right -le ($dialogRect.Right - $Padding) -and
        $childRect.Bottom -le ($dialogRect.Bottom - $Padding)
    Assert-True $inside ("{0} is outside its parent bounds. parent={1}; child={2}" -f $Name, (Format-RectValue $dialogRect), (Format-RectValue $childRect))
}

function Enter-PasswordDialog {
    param(
        [int]$ProcessId,
        [string]$Password,
        [switch]$DualInput,
        [string]$ScreenshotPath = ""
    )

    $dialog = Wait-Until -Condition {
        $script:ln2PasswordDialog = [IntPtr]::Zero
        [LockNote2FunctionalSmokeNative]::EnumWindows({
            param($hwnd, $lParam)
            [uint32]$ownerProcessId = 0
            [void][LockNote2FunctionalSmokeNative]::GetWindowThreadProcessId($hwnd, [ref]$ownerProcessId)
            if ($ownerProcessId -eq [uint32]$ProcessId -and [LockNote2FunctionalSmokeNative]::IsWindowVisible($hwnd)) {
                $pwd1 = Get-ChildById -ParentHwnd $hwnd -Id $Ids.IDC_PASSWORD1
                if ($pwd1 -ne [IntPtr]::Zero) {
                    $script:ln2PasswordDialog = $hwnd
                    return $false
                }
            }
            return $true
        }, [IntPtr]::Zero) | Out-Null
        if ($script:ln2PasswordDialog -ne [IntPtr]::Zero) { $script:ln2PasswordDialog } else { $null }
    }

    if ($dialog -eq $null) {
        throw "Password dialog was not detected."
    }

    $password1 = Get-ChildById -ParentHwnd $dialog -Id $Ids.IDC_PASSWORD1
    $password2 = Get-ChildById -ParentHwnd $dialog -Id $Ids.IDC_PASSWORD2
    $showPassword = Get-ChildById -ParentHwnd $dialog -Id $Ids.IDC_PASSWORD_SHOW
    $showPassword2 = Get-ChildById -ParentHwnd $dialog -Id $Ids.IDC_PASSWORD_SHOW2
    $status = Get-ChildById -ParentHwnd $dialog -Id $Ids.IDC_PASSWORD_STATUS
    $caps = Get-ChildById -ParentHwnd $dialog -Id $Ids.IDC_PASSWORD_CAPS
    $okButton = Get-ChildById -ParentHwnd $dialog -Id $Ids.IDOK
    $cancelButton = Get-ChildById -ParentHwnd $dialog -Id $Ids.IDCANCEL

    Assert-True ($password1 -ne [IntPtr]::Zero) "Password field was not found."
    Assert-True ($showPassword -ne [IntPtr]::Zero) "Show password icon button was not found."
    Assert-True (-not [string]::IsNullOrWhiteSpace((Get-WindowTextValue -Hwnd $showPassword))) "Show password icon button has no accessible label."
    Assert-True ($status -ne [IntPtr]::Zero) "Password status label was not found."
    $showStyle = [LockNote2FunctionalSmokeNative]::GetWindowLongPtrW($showPassword, [LockNote2FunctionalSmokeNative]::GWL_STYLE).ToInt64()
    $showButtonType = $showStyle -band [LockNote2FunctionalSmokeNative]::BS_TYPEMASK
    Assert-True ($showButtonType -ne [LockNote2FunctionalSmokeNative]::BS_CHECKBOX -and $showButtonType -ne [LockNote2FunctionalSmokeNative]::BS_AUTOCHECKBOX) "Show password still uses a checkbox style."

    $passwordRect = Get-WindowRectValue -Hwnd $password1
    $showRect = Get-WindowRectValue -Hwnd $showPassword
    $iconRightTolerance = Get-DpiScaledPx -Hwnd $dialog -Value 62
    $iconVerticalTolerance = Get-DpiScaledPx -Hwnd $dialog -Value 3
    Assert-True ($showRect.Left -ge $passwordRect.Right -and $showRect.Right -le ($passwordRect.Right + $iconRightTolerance)) ("Show password icon overlaps the field or leaves its slot. password={0}; icon={1}" -f (Format-RectValue $passwordRect), (Format-RectValue $showRect))
    Assert-True ([Math]::Abs(($showRect.Top + $showRect.Bottom) - ($passwordRect.Top + $passwordRect.Bottom)) -le 2 * $iconVerticalTolerance) ("Show password icon is not vertically centered. password={0}; icon={1}" -f (Format-RectValue $passwordRect), (Format-RectValue $showRect))
    Assert-WindowInsideDialog -DialogHwnd $dialog -ChildHwnd $password1 -Name "Password field"
    Assert-WindowInsideDialog -DialogHwnd $dialog -ChildHwnd $showPassword -Name "Show password icon"
    Assert-WindowInsideDialog -DialogHwnd $dialog -ChildHwnd $status -Name "Password status"
    Assert-WindowInsideDialog -DialogHwnd $dialog -ChildHwnd $okButton -Name "OK button"
    Assert-WindowInsideDialog -DialogHwnd $dialog -ChildHwnd $cancelButton -Name "Cancel button"

    if (-not [string]::IsNullOrWhiteSpace($ScreenshotPath)) {
        Save-WindowShot -Hwnd $dialog -Path $ScreenshotPath
    }

    $capsExpected = ([LockNote2FunctionalSmokeNative]::GetKeyState([LockNote2FunctionalSmokeNative]::VK_CAPITAL) -band 1) -ne 0
    if ($caps -ne [IntPtr]::Zero) {
        Assert-True ([LockNote2FunctionalSmokeNative]::IsWindowVisible($caps) -eq $capsExpected) "Caps Lock warning visibility does not match keyboard state."
    }

    $maskedChar = [LockNote2FunctionalSmokeNative]::SendMessageW($password1, [LockNote2FunctionalSmokeNative]::EM_GETPASSWORDCHAR, [IntPtr]::Zero, [IntPtr]::Zero).ToInt64()
    Assert-True ($maskedChar -ne 0) "Password field is not masked initially."
    Send-Command -Hwnd $dialog -CommandId $Ids.IDC_PASSWORD_SHOW
    $shownChar = [LockNote2FunctionalSmokeNative]::SendMessageW($password1, [LockNote2FunctionalSmokeNative]::EM_GETPASSWORDCHAR, [IntPtr]::Zero, [IntPtr]::Zero).ToInt64()
    Assert-True ($shownChar -eq 0) "Show password did not remove password masking."
    Send-Command -Hwnd $dialog -CommandId $Ids.IDC_PASSWORD_SHOW

    if ($DualInput) {
        Assert-True ($password2 -ne [IntPtr]::Zero) "Repeated password field was not found."
        Assert-True ($showPassword2 -ne [IntPtr]::Zero) "Repeated password show icon button was not found."
        $show2Style = [LockNote2FunctionalSmokeNative]::GetWindowLongPtrW($showPassword2, [LockNote2FunctionalSmokeNative]::GWL_STYLE).ToInt64()
        $show2ButtonType = $show2Style -band [LockNote2FunctionalSmokeNative]::BS_TYPEMASK
        Assert-True ($show2ButtonType -ne [LockNote2FunctionalSmokeNative]::BS_CHECKBOX -and $show2ButtonType -ne [LockNote2FunctionalSmokeNative]::BS_AUTOCHECKBOX) "Repeated password show button still uses a checkbox style."
        $password2Rect = Get-WindowRectValue -Hwnd $password2
        $show2Rect = Get-WindowRectValue -Hwnd $showPassword2
        Assert-True ($show2Rect.Left -ge $password2Rect.Right -and $show2Rect.Right -le ($password2Rect.Right + $iconRightTolerance)) ("Repeated password icon overlaps the field or leaves its slot. password={0}; icon={1}" -f (Format-RectValue $password2Rect), (Format-RectValue $show2Rect))
        Assert-True ([Math]::Abs(($show2Rect.Top + $show2Rect.Bottom) - ($password2Rect.Top + $password2Rect.Bottom)) -le 2 * $iconVerticalTolerance) ("Repeated password icon is not vertically centered. password={0}; icon={1}" -f (Format-RectValue $password2Rect), (Format-RectValue $show2Rect))
        Assert-WindowInsideDialog -DialogHwnd $dialog -ChildHwnd $password2 -Name "Repeated password field"
        Assert-WindowInsideDialog -DialogHwnd $dialog -ChildHwnd $showPassword2 -Name "Repeated show password icon"
        $tabReachable = @{}
        $tabCursor = $password1
        for ($i = 0; $i -lt 10; $i++) {
            $tabCursor = [LockNote2FunctionalSmokeNative]::GetNextDlgTabItem($dialog, $tabCursor, $false)
            if ($tabCursor -eq [IntPtr]::Zero) { break }
            $tabReachable[$tabCursor.ToInt64()] = $true
        }
        Assert-True ($tabReachable.ContainsKey($showPassword.ToInt64())) "First password reveal icon is not reachable from the dialog tab chain."
        Assert-True ($tabReachable.ContainsKey($password2.ToInt64())) "Repeated password field is not reachable from the dialog tab chain."
        Assert-True ($tabReachable.ContainsKey($showPassword2.ToInt64())) "Repeated password reveal icon is not reachable from the dialog tab chain."

        Send-Command -Hwnd $dialog -CommandId $Ids.IDOK
        Assert-True (-not [string]::IsNullOrWhiteSpace((Get-WindowTextValue -Hwnd $status))) "Empty password did not produce inline validation text."
        if ($ScreenshotPath) {
            # Capture only the empty-input error, before any sample password has been set.
            Assert-True ((Get-InputState $dialog).Focus -eq $password1) "Validation did not focus the empty password field."
            Save-InteractionShot $dialog ([IO.Path]::ChangeExtension($ScreenshotPath, "error.png"))
        }
        Set-WindowTextValue -Hwnd $password1 -Text "alpha"
        Set-WindowTextValue -Hwnd $password2 -Text "beta"
        Send-Command -Hwnd $dialog -CommandId $Ids.IDOK
        Assert-True (-not [string]::IsNullOrWhiteSpace((Get-WindowTextValue -Hwnd $status))) "Password mismatch did not produce inline validation text."
        Set-WindowTextValue -Hwnd $password2 -Text $Password
    }
    Set-WindowTextValue -Hwnd $password1 -Text $Password
    if ($DualInput) {
        Set-WindowTextValue -Hwnd $password2 -Text $Password
    }
    Send-Command -Hwnd $dialog -CommandId $Ids.IDOK
    return $dialog
}

function Wait-TestDialog {
    param([int]$ProcessId, [int]$ControlId, [string]$WindowClass = "#32770")
    $found = Wait-Until -Condition {
        $script:activeDialog = [IntPtr]::Zero
        [LockNote2FunctionalSmokeNative]::EnumWindows({
            param($hwnd, $lParam)
            [uint32]$owner = 0
            [void][LockNote2FunctionalSmokeNative]::GetWindowThreadProcessId($hwnd, [ref]$owner)
            if ($owner -eq $ProcessId -and [LockNote2FunctionalSmokeNative]::IsWindowVisible($hwnd) -and
                (Get-WindowClassName $hwnd) -eq $WindowClass -and
                ($ControlId -eq 0 -or (Get-ChildById $hwnd $ControlId) -ne [IntPtr]::Zero)) {
                $script:activeDialog = $hwnd
                return $false
            }
            return $true
        }, [IntPtr]::Zero) | Out-Null
        if ($script:activeDialog -ne [IntPtr]::Zero) { $script:activeDialog }
    }
    Assert-True ($null -ne $found) "Dialog containing control $ControlId did not appear."
    return $found
}

function Request-EditorClose {
    param([IntPtr]$Hwnd)
    [void][LockNote2FunctionalSmokeNative]::PostMessageW($Hwnd, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
}

function Stop-ProcessSafe {
    param([System.Diagnostics.Process]$Process)
    if ($Process -eq $null) { return }
    try {
        $Process.Refresh()
        if (-not $Process.HasExited) {
            $null = $Process.CloseMainWindow()
            $Process.WaitForExit(4000) | Out-Null
        }
    }
    catch {}
    try {
        $Process.Refresh()
        if (-not $Process.HasExited) {
            $Process.Kill()
            $Process.WaitForExit(2000) | Out-Null
        }
    }
    catch {}
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$defaultExe = if ($Platform -eq "x64") {
    Join-Path "x64" (Join-Path $Configuration "LockNote2.exe")
}
else {
    Join-Path $Configuration "LockNote2.exe"
}

$resolvedExePath = Resolve-RepoPath -PathValue $ExePath -DefaultRelative $defaultExe
$resolvedOutputDir = Resolve-RepoPath -PathValue $OutputDir -DefaultRelative "artifacts\screens\ui-functional-smoke"
New-Item -Path $resolvedOutputDir -ItemType Directory -Force | Out-Null

if (-not $SkipBuild) {
    if (-not (Get-Command msbuild -ErrorAction SilentlyContinue)) {
        throw "msbuild was not found. Run this script from a Visual Studio Developer PowerShell prompt or pass -SkipBuild."
    }

    Push-Location $repoRoot
    try {
        & msbuild ".\locknote2.sln" "/m" "/t:Build" "/p:Configuration=$Configuration;Platform=$Platform;VcpkgEnableManifest=true" "/verbosity:minimal"
        if ($LASTEXITCODE -ne 0) {
            throw "Build failed with exit code $LASTEXITCODE"
        }
    }
    finally {
        Pop-Location
    }
}

if (-not (Test-Path -LiteralPath $resolvedExePath)) {
    throw "Executable not found: $resolvedExePath"
}

$runId = (Get-Date).ToString("yyyyMMdd-HHmmss")
$summaryPath = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-summary.json"
$logPath = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId.log"
$mainShotPath = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-main.png"
$markdownShotPath = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-markdown.png"
$findShotPath = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-find.png"
$replaceShotPath = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-replace.png"
$passwordLightShotPath = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-password-light.png"
$passwordDarkShotPath = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-password-dark.png"
$interactionShots = [Collections.Generic.List[string]]::new()
$diagPath = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-diagnostics.json"
$roundtripExePath = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-roundtrip.exe"

function Write-Log {
    param([string]$Message)
    $line = "{0} {1}" -f (Get-Date).ToString("o"), $Message
    Add-Content -LiteralPath $logPath -Value $line -Encoding UTF8
    Write-Host $Message
}

$steps = New-Object System.Collections.Generic.List[object]
function Add-StepResult {
    param([string]$Name, [string]$Status, [string]$Details = "")
    $steps.Add([ordered]@{
        name = $Name
        status = $Status
        details = $Details
    })
}

function Assert-DraftProtected {
    param([string]$Directory, [string]$Marker, [string]$Password)
    # Search raw bytes, including hidden files. UTF-16 text may begin at an odd offset.
    foreach ($file in [IO.Directory]::EnumerateFiles($Directory)) {
        $raw = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($file))
        foreach ($needle in @($Marker, $Password)) {
            foreach ($encoding in @([Text.Encoding]::UTF8, [Text.Encoding]::Unicode, [Text.Encoding]::BigEndianUnicode)) {
                $pattern = [Text.Encoding]::ASCII.GetString($encoding.GetBytes($needle))
                Assert-True (-not $raw.Contains($pattern)) "Plaintext found in a recovery test file."
            }
        }
    }
}

function Submit-NoteFile {
    param([int]$ProcessId, [string]$Path)
    $picker = Wait-TestDialog $ProcessId $Ids.IDOK
    $fileName = Get-ChildById $picker 1148
    if ($fileName -eq [IntPtr]::Zero) { $fileName = Get-ChildById $picker 1152 }
    Assert-True ($fileName -ne [IntPtr]::Zero) "File name control missing."
    Set-WindowTextValue $fileName $Path
    Post-Command $picker $Ids.IDOK
    Assert-UiTransition { -not [LockNote2FunctionalSmokeNative]::IsWindowVisible($picker) } "File picker did not close."
}

function Test-NoteUpgrade {
    param([string]$CleanExe, [string]$SourceExe, [string]$Password, [string]$Text)
    $native = [LockNote2FunctionalSmokeNative]
    $version = [Diagnostics.FileVersionInfo]::GetVersionInfo($CleanExe).FileVersionRaw
    $strings = $labels.Values
    $directory = Join-Path $resolvedOutputDir ("upgrade-" + [guid]::NewGuid().ToString("N"))
    $target = Join-Path $directory "Старая заметка.exe"
    $backup = "$target.bak"
    $draft = "$target.recovery.ln2"
    $manager = $trial = $null
    [void][IO.Directory]::CreateDirectory($directory)
    try {
        $manager = Start-Process -FilePath $CleanExe -PassThru -NoNewWindow
        $frame = Wait-MainWindow $manager
        Assert-True ($null -ne $frame -and $frame -ne [IntPtr]::Zero) "Upgrade needs a clean editor."
        foreach ($scenario in @("RECOVERY", "BACKUP_EXISTS", "BUSY", "CHANGED", "TRANSIENT", "BACKUP_SAVED", "SUCCESS")) {
            $result = switch ($scenario) {
                "TRANSIENT" { "SUCCESS" }
                "CHANGED" { "BUSY" }
                default { $scenario }
            }
            [IO.File]::Copy($SourceExe, $target)
            $fixture = if ($result -eq "BACKUP_SAVED") { [version]"2.2.0.0" } else { [version]"2.3.2.0" }
            Assert-True ($native::StampPreviousVersion($SourceExe, $target, $fixture) -and
                [Diagnostics.FileVersionInfo]::GetVersionInfo($target).FileVersionRaw -eq $fixture -and
                $version -gt $fixture -and $native::SamePayload($SourceExe, $target)) "Failed to prepare a protected $fixture fixture."
            $oldHash = (Get-FileHash -LiteralPath $target).Hash
            $blocker = if ($result -eq "RECOVERY") { $draft } elseif ($result -eq "BACKUP_EXISTS") { $backup }
            if ($blocker) { [IO.File]::WriteAllText($blocker, $runId) }
            Post-Command $frame $Ids.ID_FILE_UPGRADE
            Submit-NoteFile $manager.Id $target
            if (-not $blocker) {
                $prompt = Wait-TestDialog $manager.Id $Ids.IDC_UPGRADE_TARGET
                $field = Get-ChildById $prompt $Ids.IDC_PASSWORD1
                $keep = Get-ChildById $prompt $Ids.IDC_UPGRADE_BACKUP
                $status = Get-ChildById $prompt $Ids.IDC_PASSWORD_STATUS
                $shownPath = Get-WindowTextValue (Get-ChildById $prompt $Ids.IDC_UPGRADE_TARGET)
                Assert-True ($shownPath.EndsWith([IO.Path]::GetFileName($target)) -and
                    $native::IsWindowVisible((Get-ChildById $prompt $Ids.IDC_UPGRADE_INFO))) "Missing upgrade target or instructions."
                Assert-True ($native::IsWindowVisible($keep) -and (Get-ControlState $keep $native::BM_GETCHECK) -eq 0) "Backup retention must start unchecked."
                if ($result -eq "BACKUP_SAVED") {
                    $errors = @($strings | ForEach-Object { $_["IDS_INVALID_PASSWORD"] })
                    Set-WindowTextValue $field "incorrect-$runId"
                    Post-Command $prompt $Ids.IDOK
                    Assert-UiTransition {
                        (Get-InputState $prompt).Focus -eq $field -and (Get-ControlState $field 0x000E) -eq 0 -and
                        (Get-ControlState $field $native::EM_GETPASSWORDCHAR) -ne 0 -and $native::IsWindowVisible($status) -and
                        $errors -ccontains (Get-WindowTextValue $status)
                    } "Wrong password did not clear, mask and refocus the field with an inline error."
                    Assert-True ((Get-FileHash -LiteralPath $target).Hash -eq $oldHash -and -not [IO.File]::Exists($backup)) "Wrong password modified the note or created a backup."
                    [void](Get-ControlState $keep 0x00F5) # BM_CLICK
                    Assert-True ((Get-ControlState $keep $native::BM_GETCHECK) -eq 1) "Could not enable backup retention."
                }
                Set-WindowTextValue $field $Password
                $reader = $null
                try {
                    if ($scenario -in "BUSY", "TRANSIENT") {
                        # Authentication can read the original. Publishing must still obtain exclusive access.
                        $reader = [IO.File]::Open($target, 'Open', 'Read', 'ReadWrite,Delete')
                    } elseif ($scenario -eq "CHANGED") {
                        [IO.File]::SetLastWriteTimeUtc($target, [IO.File]::GetLastWriteTimeUtc($target).AddMinutes(-1))
                    }
                    # The handler starts the worker before returning.
                    [void]$native::SendMessageW($prompt, $native::WM_COMMAND, [IntPtr]$Ids.IDOK, [IntPtr]::Zero)
                    if ($scenario -eq "TRANSIENT") {
                        # Start the short delay at staging, independently of password derivation time.
                        $staged = Wait-Until -PollMs 5 -Condition { [IO.Directory]::GetFiles($directory, '*.tmp').Length -gt 0 }
                        Assert-True $staged "The transient lock test did not observe the staged EXE."
                        Start-Sleep -Milliseconds 70
                        $reader.Dispose()
                        $reader = $null
                    }
                    Assert-UiTransition { -not $native::IsWindowVisible($prompt) } "Upgrade prompt did not close for $scenario."
                } finally {
                    if ($reader) { $reader.Dispose() }
                }
            }

            $notice = Wait-TestDialog $manager.Id $Ids.IDC_NOTE_MESSAGE
            $suffix = if ($result -like "BACKUP_*") { "`n`n$backup" } else { "" }
            $expected = @($strings | ForEach-Object { $_["IDS_UPGRADE_$result"] + $suffix })
            $actual = (Get-EditText (Get-ChildById $notice $Ids.IDC_NOTE_MESSAGE)).Replace([string][char]13, "")
            if ($expected -cnotcontains $actual) {
                $present = [IO.File]::Exists($target)
                $unchanged = $present -and (Get-FileHash -LiteralPath $target).Hash -eq $oldHash
                throw "Upgrade $scenario expected $result, received '$actual'. Target present=$present unchanged=$unchanged backup=$([IO.File]::Exists($backup))."
            }
            Request-EditorClose $notice
            Assert-UiTransition { -not $native::IsWindow($notice) -and $native::IsWindowEnabled($frame) } "Upgrade result did not return to the editor."
            if ($result -eq "BUSY") {
                Assert-True ((Get-FileHash -LiteralPath $target).Hash -eq $oldHash -and
                    [IO.Directory]::GetFiles($directory).Length -eq 1) "Upgrade modified or left files for $scenario."
            } elseif ($blocker) {
                Assert-True ((Get-FileHash -LiteralPath $target).Hash -eq $oldHash -and
                    [IO.File]::ReadAllText($blocker) -ceq $runId -and [IO.Directory]::GetFiles($directory).Length -eq 2) "Upgrade touched protected files during $result."
                [IO.File]::Delete($blocker)
            } else {
                Assert-True ([Diagnostics.FileVersionInfo]::GetVersionInfo($target).FileVersionRaw -eq $version -and
                    $native::SamePayload($SourceExe, $target)) "Upgrade did not preserve the exact ciphertext in the new version."
                if ($result -eq "BACKUP_SAVED") {
                    Assert-True ((Get-FileHash -LiteralPath $backup).Hash -eq $oldHash) "Retained backup differs from the original EXE."
                    [IO.File]::Delete($backup)
                } else {
                    Assert-True (-not [IO.File]::Exists($backup)) "Default upgrade left a backup."
                }
                # Only launch the verified current version, never the older input.
                $trial = Start-Process -FilePath $target -PassThru -NoNewWindow
                $unlock = Wait-TestDialog $trial.Id $Ids.IDC_PASSWORD1
                Assert-True ((Get-EditText (Get-ChildById $unlock $Ids.IDC_INFOTEXT)) -ceq $ru.IDS_ENTER_PASSWORD) "Upgrade lost the saved language."
                [void](Enter-PasswordDialog $trial.Id $Password)
                $window = Wait-MainWindow $trial
                Assert-True ($null -ne $window -and $window -ne [IntPtr]::Zero) "Upgraded note did not open."
                [void](Resolve-EditorHandleByExpectedText $window $Text)
                Request-EditorClose $window
                Assert-True ($trial.WaitForExit(5000)) "Upgraded note did not close."
            }
            [IO.File]::Delete($target)
            Assert-True ([IO.Directory]::GetFileSystemEntries($directory).Length -eq 0) "Upgrade left temporary files after $result."
        }
        Add-StepResult "note-upgrade" "passed" "Previous-version fixtures upgraded with unchanged ciphertext, password, language and text. Checked both backup choices, wrong password, existing drafts, short and persistent locks and revision conflicts."
    }
    finally {
        Stop-ProcessSafe $trial
        Stop-ProcessSafe $manager
        foreach ($file in @($target, $draft, $backup)) { [IO.File]::Delete($file) }
        if ([IO.Directory]::GetFileSystemEntries($directory).Length -eq 0) {
            # Windows can briefly retain the empty folder after the test editor exits.
            Assert-UiTransition {
                try { [IO.Directory]::Delete($directory); return $true }
                catch [IO.IOException] {
                    if (($_.Exception.HResult -band 0xffff) -ne 32) { throw }
                    return $false
                }
            } "Test directory remained locked after closing the editor."
        }
    }
}

function Test-CrashRecovery {
    param([string]$SourceExe, [string]$Password, [string]$SavedText, [string]$Markdown)

    # Keep deliberate process termination and file inspection inside a disposable workspace.
    $directory = Join-Path $resolvedOutputDir ("recovery-" + [guid]::NewGuid().ToString("N"))
    $exe = Join-Path $directory "note.exe"
    $sidecar = "$exe.recovery.ln2"
    $marker = "Draft-" + [guid]::NewGuid().ToString("N")
    $originalHash = (Get-FileHash -LiteralPath $SourceExe).Hash
    $trial = $null
    [void][IO.Directory]::CreateDirectory($directory)
    try {
        [IO.File]::Copy($SourceExe, $exe)
        $trial = Start-Process -FilePath $exe -PassThru -NoNewWindow
        [void](Enter-PasswordDialog $trial.Id $Password)
        $window = Wait-MainWindow $trial
        $editor = Resolve-EditorHandleByExpectedText $window $SavedText

        # Create a real draft for each outcome. Never reuse the file deleted by No.
        foreach ($choice in @($Ids.IDNO, $Ids.IDYES)) {
            $draft = "$Markdown`r`n`r`n**$marker-$choice**"
            Set-EditorContent $editor $draft
            $ready = Wait-Until -Condition {
                [IO.File]::Exists($sidecar) -and [IO.FileInfo]::new($sidecar).Length -gt 0
            }
            Assert-True ($ready -and -not $trial.HasExited) "The protected editor did not write a recovery file."
            $trial.Kill()
            Assert-True ($trial.WaitForExit(5000)) "The test editor did not terminate."
            Assert-True ((Get-FileHash -LiteralPath $exe).Hash -eq $originalHash) "Draft creation changed the saved EXE."
            Assert-DraftProtected $directory $marker $Password

            $actions = if ($choice -eq $Ids.IDNO) { @($Ids.IDCANCEL, $Ids.IDNO) } else { $Ids.IDYES }
            foreach ($action in $actions) {
                $draftHash = (Get-FileHash -LiteralPath $sidecar).Hash
                $trial = Start-Process -FilePath $exe -PassThru -NoNewWindow
                [void](Enter-PasswordDialog $trial.Id $Password)
                $prompt = Wait-TestDialog $trial.Id $Ids.IDYES
                Assert-True ((Get-InputState $prompt).Focus -eq (Get-ChildById $prompt $Ids.IDCANCEL)) "Recovery must default to Cancel."
                foreach ($id in @($Ids.IDYES, $Ids.IDNO, $Ids.IDCANCEL)) {
                    Assert-True ((Get-ChildById $prompt $id) -ne [IntPtr]::Zero) "Missing recovery action $id."
                }
                Post-Command $prompt $action
                if ($action -eq $Ids.IDCANCEL) {
                    Assert-True ($trial.WaitForExit(5000)) "Cancel did not exit recovery."
                    Assert-True ((Get-FileHash -LiteralPath $sidecar).Hash -eq $draftHash) "Cancel altered the draft."
                    Assert-True ((Get-FileHash -LiteralPath $exe).Hash -eq $originalHash) "Cancel altered the saved EXE."
                }
            }

            $window = Wait-MainWindow $trial
            Assert-True ((Get-FileHash -LiteralPath $exe).Hash -eq $originalHash) "Recovery overwrote the saved note."
            if ($choice -eq $Ids.IDNO) {
                $editor = Resolve-EditorHandleByExpectedText $window $SavedText
                Assert-True (-not [IO.File]::Exists($sidecar)) "No did not discard the draft."
                continue
            }
            $editor = Resolve-EditorHandleByExpectedText $window $draft
            Assert-True ([IO.File]::Exists($sidecar)) "Recovery discarded the draft before a successful save."
        }

        # A recovered draft must count as an edit. Cancel closing, then explicitly save it.
        Request-EditorClose $window
        Post-Command (Wait-TestDialog $trial.Id $Ids.IDYES) $Ids.IDCANCEL
        Assert-True ([string]::Equals((Get-EditText $editor), $draft)) "Cancel lost the recovered source."
        Post-Command $window $Ids.ID_FILE_SAVE
        $committed = Wait-Until -Condition {
            -not [IO.File]::Exists($sidecar) -and [IO.File]::Exists($exe) -and
                (Get-FileHash -LiteralPath $exe).Hash -ne $originalHash
        }
        Assert-True ($committed -and -not $trial.HasExited) "Ctrl+S did not commit the draft and clear recovery."
        Request-EditorClose $window
        Assert-True ($trial.WaitForExit(8000)) "The recovered note did not close after saving."

        $trial = Start-Process -FilePath $exe -PassThru -NoNewWindow
        [void](Enter-PasswordDialog $trial.Id $Password)
        $window = Wait-MainWindow $trial
        [void](Resolve-EditorHandleByExpectedText $window $draft)
        Assert-True (-not [IO.File]::Exists($sidecar)) "A clean reopen recreated the recovery file."
        Request-EditorClose $window
        Assert-True ($trial.WaitForExit(5000)) "The reopened note did not close."
        Assert-True ((Get-FileHash -LiteralPath $SourceExe).Hash -eq $originalHash) "The source EXE was modified."
        Assert-DraftProtected $directory $marker $Password
        Add-StepResult "crash-recovery" "passed" "Cancel kept the draft, No discarded it, Yes restored unsaved Markdown and Ctrl+S committed it."
    }
    finally {
        Stop-ProcessSafe $trial
        [IO.File]::Delete($sidecar)
        [IO.File]::Delete($exe)
        if ([IO.Directory]::GetFileSystemEntries($directory).Length -eq 0) { [IO.Directory]::Delete($directory) }
    }
}

function Test-FindInteraction {
    param([int]$ProcessId, [IntPtr]$Frame, [IntPtr]$Editor, [string]$ShotPrefix, [System.Windows.Forms.Keys]$OpenKey)
    $native = [LockNote2FunctionalSmokeNative]
    Send-Command $Frame $Ids.ID_EDIT_FIND
    $query = Get-ChildById $Frame $Ids.FindPanelFindEdit
    $next = Get-ChildById $Frame $Ids.FindPanelFindNextButton
    $previous = Get-ChildById $Frame $Ids.FindPanelFindPrevButton
    $options = Get-ChildById $Frame $Ids.FindPanelOptionsButton
    Set-WindowTextValue $query "theme"
    Post-ControlKey $query Return
    Assert-UiTransition {
        $range = Get-SelectionRange $Editor
        $range[1] - $range[0] -eq 5 -and (Get-EditText $Editor).Substring($range[0], 5) -ceq "theme"
    } "Enter in Find did not select the requested word."

    $current = $query
    foreach ($target in @($next, $previous, $options)) {
        Post-ControlKey $current Tab
        Assert-UiTransition { (Get-InputState $Frame).Focus -eq $target } "Tab did not reach Find control $($native::GetDlgCtrlID($target))."
        $current = $target
    }
    Post-ControlKey $options $OpenKey
    $popup = Wait-TestDialog $ProcessId $Ids.FindPanelMatchCaseButton "LockNote2.FindPanelPopupWindow"
    $match = Get-ChildById $popup $Ids.FindPanelMatchCaseButton
    $wrap = Get-ChildById $popup $Ids.FindPanelWrapButton
    # Windows can report the popup visible before the first layout pass has placed its rows.
    Assert-UiTransition {
        $firstRow = Get-WindowRectValue $match
        $secondRow = Get-WindowRectValue $wrap
        $firstRow.Right -gt $firstRow.Left -and $firstRow.Bottom -gt $firstRow.Top -and
            $secondRow.Right -gt $secondRow.Left -and $secondRow.Bottom -gt $secondRow.Top -and
            (Get-InputState $popup).Focus -eq $match
    } "Find options opened with $OpenKey did not finish layout with focus on Match case."
    foreach ($option in @($match, $wrap)) {
        Assert-True ($native::IsWindowVisible($option) -and $native::IsWindowEnabled($option) -and
            -not [string]::IsNullOrWhiteSpace((Get-WindowTextValue $option))) "Find option is hidden, disabled or unnamed."
        Assert-WindowInsideDialog $popup $option "Find option" 0
    }
    Assert-True ((Get-WindowRectValue $match).Bottom -le (Get-WindowRectValue $wrap).Top) "Find option rows overlap."
    Save-InteractionShot $popup "$ShotPrefix-find-options.png"
    Post-ControlKey $match Down
    Assert-UiTransition { (Get-InputState $popup).Focus -eq $wrap } "Down did not focus Wrap in Find options."
    Test-ButtonGesture $match "Match case"
    Test-ButtonGesture $wrap "Wrap"
    Post-ControlKey $wrap Escape
    Assert-UiTransition {
        -not $native::IsWindowVisible($popup) -and $native::IsWindowVisible($query) -and (Get-InputState $Frame).Focus -eq $query
    } "First Escape did not dismiss only the options and return focus to Find."
    Post-ControlKey $query Escape
    Assert-UiTransition {
        -not $native::IsWindowVisible($query) -and (Get-InputState $Frame).Focus -eq $Editor
    } "Second Escape did not dismiss Find and return focus to the editor."

    # Exercise cancellation separately from the keyboard path so a click cannot supply its focus.
    $before = Get-EditText $Editor
    Send-Command $Frame $Ids.ID_EDIT_REPLACE_PANEL
    Set-WindowTextValue $query "theme"
    Test-ButtonGesture $next "Find next"
    Test-ButtonGesture $previous "Find previous"
    Test-ButtonGesture $options "Find options"
    Test-ButtonGesture (Get-ChildById $Frame $Ids.FindPanelToggleButton) "Toggle replace"
    Test-ButtonGesture (Get-ChildById $Frame $Ids.FindPanelReplaceButton) "Replace"
    Test-ButtonGesture (Get-ChildById $Frame $Ids.FindPanelReplaceAllButton) "Replace all"
    Test-ButtonGesture (Get-ChildById $Frame $Ids.FindPanelCloseButton) "Close Find"
    Assert-True ($native::IsWindowVisible($query) -and -not $native::IsWindowVisible($popup) -and
        (Get-EditText $Editor) -ceq $before) "Cancelled presses changed the note or Find panel."
    # The replacement contains the search term, so an accidental second pass doubles it again.
    $all = Get-ChildById $Frame $Ids.FindPanelReplaceAllButton
    Set-WindowTextValue (Get-ChildById $Frame $Ids.FindPanelReplaceEdit) "theme theme"
    Move-TabFocus $Frame $all
    Post-ControlKey $all Return -Held
    # Escape is queued after both key-downs. Check the final text only once they have drained.
    Post-ControlKey $all Escape
    Assert-UiTransition { -not $native::IsWindowVisible($query) -and (Get-InputState $Frame).Focus -eq $Editor } "Find did not close after Replace all."
    $expected = $before.Replace("theme", "theme theme")
    Assert-True ($before -cne $expected -and (Get-EditText $Editor) -ceq $expected) "Held Enter must run Replace all exactly once."
    Set-EditorContent $Editor $before
}

function Test-EnterOnCancel {
    param([IntPtr]$Dialog, [IntPtr]$Frame)
    $native = [LockNote2FunctionalSmokeNative]
    $cancel = Get-ChildById $Dialog $Ids.IDCANCEL
    Move-TabFocus $Dialog $cancel
    Post-ControlKey $cancel Return
    Assert-UiTransition { -not $native::IsWindowVisible($Dialog) -and $native::IsWindowEnabled($Frame) } "Enter on Cancel did not dismiss the dialog."
}

function Test-PaletteInteraction {
    param([int]$ProcessId, [IntPtr]$Frame, [string]$ShotPrefix)
    $native = [LockNote2FunctionalSmokeNative]
    Post-Command $Frame $Ids.ID_VIEW_COMMAND_PALETTE
    $palette = Wait-TestDialog $ProcessId $Ids.IDC_COMMAND_PALETTE_SEARCH
    $search = Get-ChildById $palette $Ids.IDC_COMMAND_PALETTE_SEARCH
    $list = Get-ChildById $palette $Ids.IDC_COMMAND_PALETTE_LIST
    $label = Get-ChildById $palette $Ids.IDC_COMMAND_PALETTE_STATUS
    $emptyMessage = Get-ChildById $palette 0 # The dialog's only unnumbered static control.
    $ok = Get-ChildById $palette $Ids.IDOK
    $cancel = Get-ChildById $palette $Ids.IDCANCEL
    Assert-True ((Get-InputState $palette).Focus -eq $search -and $native::IsWindowEnabled($ok) -and
        $native::IsWindowVisible($list) -and -not $native::IsWindowVisible($emptyMessage) -and
        (Get-ControlState $list $native::LB_GETCOUNT) -gt 1 -and (Get-ControlState $list $native::LB_GETCURSEL) -eq 0) "Unexpected initial command palette state."
    Save-InteractionShot $palette "$ShotPrefix-palette.png"
    Post-ControlKey $search Down
    Assert-UiTransition { (Get-ControlState $list $native::LB_GETCURSEL) -eq 1 } "Down did not advance the palette selection."
    Post-ControlKey $search Up
    Assert-UiTransition { (Get-ControlState $list $native::LB_GETCURSEL) -eq 0 } "Up did not restore the palette selection."
    Post-ControlKey $search PageDown
    Assert-UiTransition { (Get-ControlState $list $native::LB_GETCURSEL) -gt 1 } "Page Down did not move past the second command."
    Post-ControlKey $search PageUp
    Assert-UiTransition { (Get-ControlState $list $native::LB_GETCURSEL) -eq 0 } "Page Up did not return to the first command."
    Set-WindowTextValue $search "missing-command-$runId"
    Assert-True ((Get-ControlState $list $native::LB_GETCOUNT) -eq 0 -and -not $native::IsWindowEnabled($ok) -and
        (Get-InputState $palette).Focus -eq $search) "No-result palette left a command enabled or lost keyboard focus."
    Assert-True ($native::IsWindowVisible($label) -and $native::IsWindowVisible($emptyMessage) -and
        -not $native::IsWindowVisible($list) -and (Get-WindowClassName $emptyMessage) -eq "Static" -and
        -not [string]::IsNullOrWhiteSpace((Get-WindowTextValue $emptyMessage))) "Palette did not replace the empty list with a visible message."
    Save-InteractionShot $palette "$ShotPrefix-palette-empty.png"
    Set-WindowTextValue $search "theme"
    Assert-True ((Get-ControlState $list $native::LB_GETCURSEL) -eq 0 -and $native::IsWindowEnabled($ok) -and
        $native::IsWindowVisible($list) -and -not $native::IsWindowVisible($emptyMessage)) "Palette did not recover when commands matched."
    Test-ButtonGesture $ok "Palette Run"
    Test-ButtonGesture $cancel "Palette Cancel"
    Post-ControlKey (Get-InputState $palette).Focus Escape
    Assert-UiTransition { -not $native::IsWindowVisible($palette) -and $native::IsWindowEnabled($Frame) } "Escape did not dismiss the command palette."

    # BS_OWNERDRAW previously sent Enter on Cancel to the default command.
    Post-Command $Frame $Ids.ID_VIEW_COMMAND_PALETTE
    $palette = Wait-TestDialog $ProcessId $Ids.IDC_COMMAND_PALETTE_SEARCH
    $search = Get-ChildById $palette $Ids.IDC_COMMAND_PALETTE_SEARCH
    Set-WindowTextValue $search "Find"
    Assert-True ($native::IsWindowEnabled((Get-ChildById $palette $Ids.IDOK))) "Missing command in the palette."
    Test-EnterOnCancel $palette $Frame
    # The palette posts its command to the frame. Let the queue drain before checking Find.
    Start-Sleep -Milliseconds 180
    Assert-True (-not $native::IsWindowVisible((Get-ChildById $Frame $Ids.FindPanelFindEdit))) "Enter on Cancel executed Find."
}

function Invoke-NoteButton {
    param([IntPtr]$Window, [int]$Id)
    $button = Get-ChildById $Window $Id
    $native = [LockNote2FunctionalSmokeNative]
    Assert-True ($native::IsWindowVisible($button) -and $native::IsWindowEnabled($button)) "Button $Id is unavailable."
    [void]$native::SendMessageW($button, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) # BM_CLICK
}

function Wait-EditorMenu {
    param([int]$ProcessId, [int]$ControlId, [string]$Path)
    $menu = Wait-TestDialog $ProcessId $ControlId 'LockNote2.EditorTools'
    $item = Get-ChildById $menu $ControlId
    Assert-UiTransition {
        $rect = Get-WindowRectValue $item
        $rect.Right -gt $rect.Left -and $rect.Bottom -gt $rect.Top -and
            [LockNote2FunctionalSmokeNative]::IsWindowVisible($item)
    } "Editor menu item $ControlId was not laid out."
    Assert-WindowInsideDialog $menu $item "Editor menu item $ControlId" 0
    Save-InteractionShot $menu $Path
    return $menu
}

function Test-MarkdownTools {
    param([int]$ProcessId, [IntPtr]$Frame, [IntPtr]$Editor, [string]$ShotPrefix)
    $native = [LockNote2FunctionalSmokeNative]
    $bar = Get-ChildById $Frame $Ids.IDC_FORMAT_BAR
    Assert-True ($native::IsWindowVisible($bar)) "The formatting bar is missing."
    $title = 'Север 🌊'
    Set-EditorContent $Editor $title
    Post-ControlKey $Editor F6
    Assert-UiTransition {
        $focus = (Get-InputState $Frame).Focus
        $focus -ne [IntPtr]::Zero -and (Get-ChildById $bar ($native::GetDlgCtrlID($focus))) -eq $focus
    } "F6 did not focus the formatting bar."
    Test-ButtonGesture (Get-InputState $Frame).Focus 'Formatting bar'
    Post-ControlKey (Get-InputState $Frame).Focus Escape
    Assert-UiTransition { (Get-InputState $Frame).Focus -eq $Editor } "Escape did not leave the formatting bar."
    Assert-True ((Get-EditText $Editor) -ceq $title) "Cancelled toolbar press changed the note."

    Invoke-NoteButton $bar $Ids.ID_MD_HEADINGS
    $menu = Wait-EditorMenu $ProcessId $Ids.ID_MD_H2 "$ShotPrefix-headings.png"
    Test-ButtonGesture (Get-ChildById $menu $Ids.ID_MD_H2) 'Heading option'
    Post-ControlKey (Get-InputState $menu).Focus Escape
    Assert-UiTransition {
        -not $native::IsWindowVisible($menu) -and (Get-InputState $Frame).Focus -eq $Editor
    } "Escape did not close the heading choices and return focus."
    Assert-True ((Get-EditText $Editor) -ceq $title) "Dismissed heading choices changed the note."
    Post-ControlKey $Editor F6
    Assert-UiTransition { (Get-InputState $Frame).Focus -ne $Editor } "F6 did not return to the formatting bar."
    $heading = Get-ChildById $bar $Ids.ID_MD_HEADINGS
    for ($i = 0; $i -lt 3; $i++) {
        $focus = (Get-InputState $Frame).Focus
        if ($focus -eq $heading) { break }
        Post-ControlKey $focus Right
        Assert-UiTransition { (Get-InputState $Frame).Focus -ne $focus } "Arrow key did not move toolbar focus."
    }
    Post-ControlKey $heading Down
    $menu = Wait-TestDialog $ProcessId $Ids.ID_MD_H1 'LockNote2.EditorTools'
    $first = Get-ChildById $menu $Ids.ID_MD_H1
    Assert-UiTransition { (Get-InputState $menu).Focus -eq $first } "Keyboard menu did not focus H1."
    Assert-True ($native::PostMessageW($first, $native::WM_KEYDOWN, [IntPtr]13, [IntPtr]1)) "Cannot choose heading."
    Assert-UiTransition { (Get-EditText $Editor) -ceq "# $title" -and (Get-InputState $Frame).Focus -eq $Editor } "Heading activation failed."
    Assert-True ($native::PostMessageW($Editor, $native::WM_KEYDOWN, [IntPtr]13, [IntPtr]0x40000001)) "Cannot repeat Enter."
    Assert-True ($native::PostMessageW($Editor, $native::WM_KEYUP, [IntPtr]13, [IntPtr]([int]0xC0000001))) "Cannot release Enter."
    Post-ControlKey $Editor F6
    Assert-UiTransition { (Get-InputState $Frame).Focus -ne $Editor } "Keyboard focus did not return to the bar."
    Assert-True ((Get-EditText $Editor) -ceq "# $title") "Held Enter inserted a newline after heading selection."
    Post-ControlKey (Get-InputState $Frame).Focus Escape
    Assert-UiTransition { (Get-InputState $Frame).Focus -eq $Editor } "Escape did not leave the bar."
    foreach ($level in 2..6) {
        Send-Command $Frame ($Ids.ID_MD_H1 + $level - 1)
        Assert-True ((Get-EditText $Editor) -ceq (('#' * $level) + " $title")) "H$level changed the title."
    }
    Send-Command $Frame $Ids.ID_MD_PARAGRAPH
    Assert-True ((Get-EditText $Editor) -ceq $title) "Paragraph did not restore plain text."

    [void]$native::SendMessageW($Editor, 0x00B1, [IntPtr]0, [IntPtr]5)
    Assert-True ($native::PostMessageW($Editor, 0x007B, $Editor, [IntPtr](-1))) "Cannot open the editor context menu."
    $menu = Wait-EditorMenu $ProcessId $Ids.ID_MD_DELETE "$ShotPrefix-editor-menu.png"
    Invoke-NoteButton $menu $Ids.ID_MD_DELETE
    Assert-UiTransition { (Get-EditText $Editor) -ceq ' 🌊' } "Delete in the context menu changed the wrong selection."
    Send-Command $Frame $Ids.ID_EDIT_UNDO
    Assert-True ((Get-EditText $Editor) -ceq $title) "Undo did not restore the deleted text."

    foreach ($style in @(@($Ids.ID_MARKDOWN_BOLD,'**'), @($Ids.ID_MARKDOWN_ITALIC,'*'), @($Ids.ID_MARKDOWN_STRIKE,'~~'))) {
        [void]$native::SendMessageW($Editor, 0x00B1, [IntPtr]0, [IntPtr]5)
        Invoke-NoteButton $bar $style[0]
        Assert-UiTransition { (Get-EditText $Editor) -ceq ($style[1] + 'Север' + $style[1] + ' 🌊') } "Formatting button $($style[0]) lost Unicode."
        Invoke-NoteButton $bar $style[0]
        Assert-UiTransition { (Get-EditText $Editor) -ceq $title } "Repeating formatting did not restore the title."
    }
    $plain = "$title`r`nÉcole"
    Set-EditorContent $Editor $plain
    [void]$native::SendMessageW($Editor, 0x00B1, [IntPtr]0, [IntPtr](-1))
    Invoke-NoteButton $bar $Ids.ID_MD_LISTS
    $menu = Wait-EditorMenu $ProcessId $Ids.ID_MD_BULLET "$ShotPrefix-lists.png"
    foreach ($id in $Ids.ID_MD_INDENT, $Ids.ID_MD_OUTDENT) {
        Assert-True (-not $native::IsWindowEnabled((Get-ChildById $menu $id))) "Indentation enabled outside a list."
    }
    Invoke-NoteButton $menu $Ids.ID_MD_BULLET
    $bullets = "- $title`r`n- École"
    Assert-UiTransition { (Get-EditText $Editor) -ceq $bullets -and (Get-InputState $Frame).Focus -eq $Editor } "Bullet click lost the selection."
    Post-ControlKey $Editor Tab
    Assert-UiTransition { (Get-EditText $Editor) -ceq "    - $title`r`n    - École" } "Tab did not indent both bullets."
    Send-Command $Frame $Ids.ID_MD_OUTDENT
    Assert-True ((Get-EditText $Editor) -ceq $bullets) "Outdent lost a bullet."
    Send-Command $Frame $Ids.ID_MD_INDENT
    Assert-True ((Get-EditText $Editor) -ceq "    - $title`r`n    - École") "Indent command disagreed with Tab."
    Send-Command $Frame $Ids.ID_MD_OUTDENT
    Send-Command $Frame $Ids.ID_MD_NUMBER
    $numbered = "1. $title`r`n2. École"
    Assert-True ((Get-EditText $Editor) -ceq $numbered) "Numbering lost an item."
    Send-Command $Frame $Ids.ID_MD_TASK
    Assert-True ((Get-EditText $Editor) -ceq "- [ ] $title`r`n- [ ] École") "Task conversion lost a line."
    Send-Command $Frame $Ids.ID_EDIT_UNDO
    Assert-True ((Get-EditText $Editor) -ceq $numbered) "Undo did not reverse the entire task conversion."
    foreach ($sample in @(@('- Item','- '), @('9. Item','10. '), @('- [x] Готово','- [ ] '))) {
        Set-EditorContent $Editor $sample[0]
        $end = [IntPtr]$sample[0].Length
        [void]$native::SendMessageW($Editor, 0x00B1, $end, $end)
        Post-ControlKey $Editor Return
        Assert-UiTransition { (Get-EditText $Editor) -ceq ($sample[0] + "`r`n" + $sample[1]) } "Enter did not continue $($sample[0])."
        Post-ControlKey $Editor Return
        Assert-UiTransition { (Get-EditText $Editor) -ceq ($sample[0] + "`r`n") } "A second Enter did not exit the list."
    }
    Set-EditorContent $Editor "## $title`r`n- [x] École`r`n- [ ] Water"
    Save-InteractionShot $Frame "$ShotPrefix-markdown-tools.png"
}

function Test-TableTools {
    param([int]$ProcessId, [IntPtr]$Frame, [IntPtr]$Editor, [string]$ShotPrefix)
    $native = [LockNote2FunctionalSmokeNative]
    Set-EditorContent $Editor ''
    Invoke-NoteButton (Get-ChildById $Frame $Ids.IDC_FORMAT_BAR) $Ids.ID_MD_TABLE
    $grid = Wait-EditorMenu $ProcessId $Ids.ID_MD_GRID_LAST "$ShotPrefix-table-grid.png"
    foreach ($id in ($Ids.ID_MD_GRID_FIRST)..($Ids.ID_MD_GRID_LAST)) {
        $cell = Get-ChildById $grid $id
        Assert-True ($native::IsWindowVisible($cell) -and $native::IsWindowEnabled($cell)) "Missing grid cell $id."
        Assert-WindowInsideDialog $grid $cell "Grid cell $id" 0
    }
    $choice = $Ids.ID_MD_GRID_FIRST + 7 # Two rows, three columns.
    Test-ButtonGesture (Get-ChildById $grid $choice) 'Table grid'
    Assert-True ((Get-EditText $Editor) -ceq '') "Cancelled grid press inserted a table."
    Post-ControlKey (Get-InputState $grid).Focus Home
    foreach ($index in 0,5,6,7) {
        if ($index -ne 0) {
            $key = if ($index -eq 5) { 'Down' } else { 'Right' }
            Post-ControlKey (Get-InputState $grid).Focus $key
        }
        Assert-UiTransition {
            (Get-InputState $grid).Focus -eq (Get-ChildById $grid ($Ids.ID_MD_GRID_FIRST + $index))
        } "Grid navigation missed cell $index."
    }
    Save-InteractionShot $grid "$ShotPrefix-table-choice.png"
    # A pointer leaving the grid must restore the keyboard choice.
    $other = Get-ChildById $grid $Ids.ID_MD_GRID_FIRST
    [void]$native::SendMessageW($other, $native::WM_MOUSEMOVE, [IntPtr]::Zero, [IntPtr]0x00050005)
    [void]$native::SendMessageW($other, $native::WM_MOUSELEAVE, [IntPtr]::Zero, [IntPtr]::Zero)
    Post-ControlKey (Get-ChildById $grid $choice) Return
    $blank = '|     |     |     |'
    $table = "$blank`r`n| --- | --- | --- |`r`n$blank`r`n"
    Assert-UiTransition { (Get-EditText $Editor) -ceq $table -and (Get-InputState $Frame).Focus -eq $Editor } "Grid inserted the wrong table."
    foreach ($offset in 2,8,14,42) {
        if ($offset -ne 2) { Post-ControlKey $Editor Tab }
        Assert-UiTransition {
            $range = Get-SelectionRange $Editor
            $range[0] -eq $offset -and $range[1] -eq $offset
        } "Tab missed table cell at $offset."
    }
    Assert-True ((Get-EditText $Editor) -ceq $table) "Tab modified an already formatted table."

    # Keep CR offsets for selections, and compare the actual source returned through WM_GETTEXT.
    $source = "| A | B |`r`n| --- | --- |`r`n| Лес | 🌊 |`r`n| C | D |"
    $raw = $source.Replace("`r`n","`r")
    $caret = [IntPtr]$raw.IndexOf('Лес', [StringComparison]::Ordinal)
    Set-EditorContent $Editor $source
    [void]$native::SendMessageW($Editor, 0x00B1, $caret, $caret)
    Invoke-NoteButton (Get-ChildById $Frame $Ids.IDC_FORMAT_BAR) $Ids.ID_MD_TABLE
    $menu = Wait-EditorMenu $ProcessId $Ids.ID_MD_ROW_ABOVE "$ShotPrefix-table-menu.png"
    Invoke-NoteButton $menu $Ids.ID_MD_SELECT_ROW
    Assert-UiTransition {
        $range = Get-SelectionRange $Editor
        $raw.Substring($range[0], $range[1] - $range[0]) -ceq '| Лес | 🌊 |' -and (Get-InputState $Frame).Focus -eq $Editor
    } "Select row did not preserve the Unicode row."
    Send-Command $Frame $Ids.ID_MD_SELECT_TABLE
    $selected = Get-SelectionRange $Editor
    Assert-True ($selected[0] -eq 0 -and $selected[1] -eq $raw.Length -and (Get-EditText $Editor) -ceq $source) "Select table modified the source."

    foreach ($operation in 'FORMAT_TABLE','ALIGN_LEFT','ALIGN_CENTER','ALIGN_RIGHT','ROW_ABOVE','ROW_BELOW','COLUMN_LEFT','COLUMN_RIGHT','DELETE_ROW','DELETE_COLUMN','DELETE_TABLE') {
        [void]$native::SendMessageW($Editor, 0x00B1, $caret, $caret)
        Send-Command $Frame ($Ids["ID_MD_$operation"])
        $changed = Get-EditText $Editor
        $rows = $changed -split "`r`n"
        $valid = switch ($operation) {
            'FORMAT_TABLE'  { $rows[0] -ceq '| A   | B   |' -and $rows[2].Contains('🌊') }
            'ALIGN_LEFT'    { $rows[1] -match '^\| :-+ \|' }
            'ALIGN_CENTER'  { $rows[1] -match '^\| :-+: \|' }
            'ALIGN_RIGHT'   { $rows[1] -match '^\| -+: \|' }
            'ROW_ABOVE'     { $rows.Count -eq 5 -and $rows[3].Contains('Лес') }
            'ROW_BELOW'     { $rows.Count -eq 5 -and $rows[2].Contains('Лес') }
            'COLUMN_LEFT'   { $rows[2] -match '^\|\s*\|\s*Лес\s*\|\s*🌊\s*\|$' }
            'COLUMN_RIGHT'  { $rows[2] -match '^\|\s*Лес\s*\|\s*\|\s*🌊\s*\|$' }
            'DELETE_ROW'    { $rows.Count -eq 3 -and -not $changed.Contains('Лес') -and $rows[2].Contains('D') }
            'DELETE_COLUMN' { -not $changed.Contains('Лес') -and $rows[2] -match '^\|\s*🌊\s*\|$' }
            'DELETE_TABLE'  { $changed.Length -eq 0 }
        }
        Assert-True $valid "Unexpected table result for $operation."
        if ($operation -eq 'ALIGN_CENTER') { Save-InteractionShot $Frame "$ShotPrefix-table.png" }
        Send-Command $Frame $Ids.ID_EDIT_UNDO
        Assert-True ((Get-EditText $Editor) -ceq $source) "Undo after $operation changed the original table."
    }
}

function Test-WrappedTable {
    param([IntPtr]$Frame, [IntPtr]$Editor, [string]$ShotPrefix)
    $long = 'Дорога к маяку 🌊 ведёт вдоль берега. ' * 6
    $rows = "| Time | Stop | Plan |`r`n| --- | --- | --- |`r`n| 9 | Port | Breakfast |`r`n| 12 | Café | $long|"
    $previous = Get-EditText $Editor
    Set-EditorContent $Editor $rows
    $selection = (Get-SelectionRange $Editor) -join ','
    Assert-UiTransition { (Get-ControlState $Editor 0x00BA) -gt 4 } "Long table cell did not wrap."
    Send-Command $Frame $Ids.ID_NOTE_WRAP
    Assert-UiTransition { (Get-ControlState $Editor 0x00BA) -eq 4 } "Table did not return to four source lines."
    Send-Command $Frame $Ids.ID_NOTE_WRAP
    Send-Command $Frame $Ids.ID_NOTE_ZOOM_IN
    Assert-UiTransition { (Get-ControlState $Editor 0x00BA) -gt 4 } "Wrapped grid did not reflow after zoom."

    # The header and two rows need four continuous horizontal rules. Sample
    # across the editor, without assuming a theme color or a DPI scale.
    $path = "$ShotPrefix-wrapped-table.png"
    Assert-UiTransition {
        [void][LockNote2FunctionalSmokeNative]::DwmFlush()
        Save-WindowShot $Editor $path
        $image = [Drawing.Bitmap]::FromFile($path)
        try {
            $lines = 0
            $x = [int]($image.Width / 8)
            for ($y = 0; $y -lt $image.Height - 1; $y++) {
                $color = $image.GetPixel($x, $y).ToArgb()
                if ($image.GetPixel($x, ($y + 1)).ToArgb() -eq $color -or
                    ($y -gt 0 -and $image.GetPixel($x, ($y - 1)).ToArgb() -eq $color)) { continue }
                $i = 2
                while ($i -le 7 -and $image.GetPixel(($x * $i), $y).ToArgb() -eq $color) { $i++ }
                if ($i -gt 7) { $lines++ }
            }
            return $lines -ge 4
        } finally { $image.Dispose() }
    } "Missing grid borders in the wrapped table."
    $interactionShots.Add($path)
    $native = [LockNote2FunctionalSmokeNative]
    $horizontalScroll = 0x00100000 # WS_HSCROLL
    Assert-UiTransition {
        ($native::GetWindowLongPtrW($Editor, $native::GWL_STYLE).ToInt64() -band $horizontalScroll) -eq 0
    } "Wrapped table still has a horizontal scrollbar."
    Send-Command $Frame $Ids.ID_NOTE_ZOOM_RESET
    Assert-True ((Get-EditText $Editor) -ceq $rows -and ((Get-SelectionRange $Editor) -join ',') -eq $selection) "Wrapping changed the Markdown or caret."
    Send-Command $Frame $Ids.ID_EDIT_UNDO
    Assert-True ((Get-EditText $Editor) -ceq $previous) "Reflow changed the undo history."
}

function Set-SettingsChoice {
    param([IntPtr]$Dialog, [int]$Id, [int]$Index)
    $native = [LockNote2FunctionalSmokeNative]
    $combo = Get-ChildById $Dialog $Id
    $result = $native::SendMessageW($combo, 0x014E, [IntPtr]$Index, [IntPtr]::Zero) # CB_SETCURSEL
    Assert-True ($result.ToInt32() -eq $Index) "Settings combo $Id rejected index $Index."
    [void]$native::SendMessageW($Dialog, $native::WM_COMMAND, [IntPtr](0x10000 -bor $Id), $combo) # CBN_SELCHANGE
}

function Test-EditorSettings {
    param([int]$ProcessId, [IntPtr]$Frame, [IntPtr]$Editor, [string]$ShotPrefix, [string]$Theme)
    $native = [LockNote2FunctionalSmokeNative]
    $before = Get-EditText $Editor
    $bar = Get-ChildById $Frame $Ids.IDC_FORMAT_BAR
    $selected = $Ids["IDC_SETTINGS_$Theme"]
    $alternate = if ($Theme -eq 'Dark') { $Ids.IDC_SETTINGS_LIGHT } else { $Ids.IDC_SETTINGS_DARK }
    $open = {
        if ($native::IsWindowVisible($bar)) { Invoke-NoteButton $bar $Ids.ID_NOTE_SETTINGS }
        else { Post-Command $Frame $Ids.ID_NOTE_SETTINGS }
        $dialog = Wait-TestDialog $ProcessId $Ids.IDC_SETTINGS_THEME
        Assert-UiTransition {
            (Get-InputState $dialog).Focus -eq (Get-ChildById $dialog $Ids.IDC_SETTINGS_THEME)
        } "Settings opened without focus on the theme section."
        return $dialog
    }
    $check = { param($id) Get-ControlState (Get-ChildById $dialog $id) $native::BM_GETCHECK }
    $choice = { param($id) Get-ControlState (Get-ChildById $dialog $id) 0x0147 } # CB_GETCURSEL
    $dialog = & $open
    $face = & $choice $Ids.IDC_SETTINGS_FACE
    $size = & $choice $Ids.IDC_SETTINGS_SIZE
    $wrap = & $check $Ids.IDC_SETTINGS_WRAP
    $faces = Get-ControlState (Get-ChildById $dialog $Ids.IDC_SETTINGS_FACE) 0x0146 # CB_GETCOUNT
    Assert-True (($face -ge 0) -and ($size -ge 0) -and ($faces -gt 0) -and (& $check $selected) -eq 1 -and
        (& $check $Ids.IDC_SETTINGS_TOOLBAR) -eq 1) "Settings do not reflect the editor."
    Save-InteractionShot $dialog "$ShotPrefix-settings.png"
    foreach ($section in $Ids.IDC_SETTINGS_THEME, $Ids.IDC_SETTINGS_FONT) {
        $childId = if ($section -eq $Ids.IDC_SETTINGS_THEME) { $selected } else { $Ids.IDC_SETTINGS_PREVIEW }
        $contents = Get-ChildById $dialog $childId
        Test-ButtonGesture (Get-ChildById $dialog $section) "Settings section $section"
        Invoke-NoteButton $dialog $section
        Assert-True (-not $native::IsWindowVisible($contents)) "Section $section did not collapse."
    }
    foreach ($id in $Ids.IDC_SETTINGS_WRAP, $Ids.IDC_SETTINGS_TOOLBAR, $Ids.IDOK, $Ids.IDCANCEL) {
        $control = Get-ChildById $dialog $id
        Assert-True ($native::IsWindowVisible($control)) "Collapsing settings hid $id."
        Assert-WindowInsideDialog $dialog $control "Collapsed settings control $id" 0
    }
    Save-InteractionShot $dialog "$ShotPrefix-settings-collapsed.png"
    foreach ($section in $Ids.IDC_SETTINGS_THEME, $Ids.IDC_SETTINGS_FONT) { Invoke-NoteButton $dialog $section }
    foreach ($id in $selected, $Ids.IDC_SETTINGS_FACE, $Ids.IDC_SETTINGS_PREVIEW, $Ids.IDC_SETTINGS_TOOLBAR) {
        $control = Get-ChildById $dialog $id
        Assert-True ($native::IsWindowVisible($control)) "Expanding settings did not restore $id."
        Assert-WindowInsideDialog $dialog $control "Settings control $id" 0
    }

    $nextFace = ($face + 1) % $faces
    $nextSize = if ($size -eq 5) { 4 } else { 5 }
    $change = {
        Invoke-NoteButton $dialog $Ids.IDC_SETTINGS_SYSTEM
        Assert-True ((& $check $Ids.IDC_SETTINGS_SYSTEM) -eq 1) "System theme did not select."
        Invoke-NoteButton $dialog $alternate
        Assert-True ((& $check $alternate) -eq 1 -and (& $check $selected) -eq 0) "Theme choices were not exclusive."
        Set-SettingsChoice $dialog $Ids.IDC_SETTINGS_FACE $nextFace
        Set-SettingsChoice $dialog $Ids.IDC_SETTINGS_SIZE $nextSize
        Invoke-NoteButton $dialog $Ids.IDC_SETTINGS_WRAP
        Invoke-NoteButton $dialog $Ids.IDC_SETTINGS_TOOLBAR
    }
    & $change
    Save-InteractionShot $dialog "$ShotPrefix-settings-preview.png"
    Test-ButtonGesture (Get-ChildById $dialog $Ids.IDCANCEL) 'Settings cancel'
    Post-ControlKey (Get-InputState $dialog).Focus Escape
    Assert-UiTransition {
        -not $native::IsWindowVisible($dialog) -and $native::IsWindowVisible($bar) -and (Get-InputState $Frame).Focus -eq $Editor
    } "Escape did not cancel settings and restore focus."

    $dialog = & $open
    Assert-True ((& $check $selected) -eq 1 -and (& $check $Ids.IDC_SETTINGS_WRAP) -eq $wrap -and
        (& $choice $Ids.IDC_SETTINGS_FACE) -eq $face -and (& $choice $Ids.IDC_SETTINGS_SIZE) -eq $size) "Cancelled settings were applied."
    & $change
    Post-Command $dialog $Ids.IDOK
    Assert-UiTransition {
        -not $native::IsWindowVisible($bar) -and (Get-InputState $Frame).Focus -eq $Editor
    } "Apply did not hide the toolbar and restore focus."
    Assert-True ((Get-EditText $Editor) -ceq $before) "Applying settings modified Markdown."

    $dialog = & $open
    Assert-True ((& $check $alternate) -eq 1 -and (& $check $Ids.IDC_SETTINGS_WRAP) -ne $wrap -and
        (& $check $Ids.IDC_SETTINGS_TOOLBAR) -eq 0 -and (& $choice $Ids.IDC_SETTINGS_FACE) -eq $nextFace -and
        (& $choice $Ids.IDC_SETTINGS_SIZE) -eq $nextSize) "Settings did not reflect the applied choices."
    Invoke-NoteButton $dialog $selected
    Set-SettingsChoice $dialog $Ids.IDC_SETTINGS_FACE $face
    Set-SettingsChoice $dialog $Ids.IDC_SETTINGS_SIZE $size
    Invoke-NoteButton $dialog $Ids.IDC_SETTINGS_WRAP
    Post-Command $dialog $Ids.IDOK
    Send-Command $Frame $Ids.ID_MD_BAR
    Assert-UiTransition {
        $native::IsWindowVisible((Get-ChildById $Frame $Ids.IDC_FORMAT_BAR)) -and (Get-InputState $Frame).Focus -eq $Editor
    } "The View command did not restore the toolbar."
    Assert-True ((Get-EditText $Editor) -ceq $before) "Restoring settings damaged the source."
}

function Test-PasswordInteraction {
    param([int]$ProcessId, [IntPtr]$Frame, [IntPtr]$Editor)
    $native = [LockNote2FunctionalSmokeNative]
    $before = Get-EditText $Editor
    Post-Command $Frame $Ids.ID_FILE_SAVE
    $dialog = Wait-TestDialog $ProcessId $Ids.IDC_PASSWORD1
    $first = Get-ChildById $dialog $Ids.IDC_PASSWORD1
    $second = Get-ChildById $dialog $Ids.IDC_PASSWORD2
    $reveal = Get-ChildById $dialog $Ids.IDC_PASSWORD_SHOW
    $hiddenLabel = Get-WindowTextValue $reveal
    Post-ControlKey $first Tab
    Assert-UiTransition { (Get-InputState $dialog).Focus -eq $reveal } "Tab did not reach the password reveal button."
    Post-ControlKey $reveal Space
    Assert-UiTransition {
        (Get-ControlState $first $native::EM_GETPASSWORDCHAR) -eq 0 -and (Get-WindowTextValue $reveal) -ne $hiddenLabel
    } "Space did not reveal the empty field and update its accessible label."
    Post-ControlKey $reveal Return
    Assert-UiTransition {
        (Get-ControlState $first $native::EM_GETPASSWORDCHAR) -ne 0 -and (Get-WindowTextValue $reveal) -eq $hiddenLabel
    } "Enter did not restore password masking and the original label."
    Post-ControlKey $reveal Tab
    Assert-UiTransition { (Get-InputState $dialog).Focus -eq $second } "Tab did not reach the confirmation field."
    # A held Enter on the second eye must neither expose the first field nor submit a valid form.
    $reveal2 = Get-ChildById $dialog $Ids.IDC_PASSWORD_SHOW2
    $label2 = Get-WindowTextValue $reveal2
    Set-WindowTextValue $first "Example-Only!"
    Set-WindowTextValue $second "Example-Only!"
    Post-ControlKey $second Tab
    Assert-UiTransition { (Get-InputState $dialog).Focus -eq $reveal2 } "Tab missed the confirmation reveal button."
    Post-ControlKey $reveal2 Return -Held
    Post-ControlKey $reveal2 Tab
    Assert-UiTransition { (Get-InputState $dialog).Focus -ne $reveal2 } "Tab did not leave the confirmation reveal button."
    Assert-True ($native::IsWindowVisible($dialog) -and
        (Get-ControlState $first $native::EM_GETPASSWORDCHAR) -ne 0 -and
        (Get-ControlState $second $native::EM_GETPASSWORDCHAR) -eq 0 -and
        (Get-WindowTextValue $reveal) -eq $hiddenLabel -and (Get-WindowTextValue $reveal2) -ne $label2) "Held Enter did not reveal only the confirmation."
    Send-Command $dialog $Ids.IDC_PASSWORD_SHOW2
    Assert-True ((Get-ControlState $second $native::EM_GETPASSWORDCHAR) -ne 0 -and
        (Get-WindowTextValue $reveal2) -eq $label2) "Confirmation masking or label was not restored."
    Set-WindowTextValue $first ""
    Set-WindowTextValue $second ""

    Test-ButtonGesture $reveal "Password reveal"
    Test-ButtonGesture $reveal2 "Confirmation reveal"
    Assert-True ((Get-ControlState $first $native::EM_GETPASSWORDCHAR) -ne 0 -and
        (Get-ControlState $second $native::EM_GETPASSWORDCHAR) -ne 0) "A cancelled press revealed a password field."
    Test-ButtonGesture (Get-ChildById $dialog $Ids.IDOK) "Password OK"
    Assert-True ([string]::IsNullOrWhiteSpace((Get-WindowTextValue (Get-ChildById $dialog $Ids.IDC_PASSWORD_STATUS)))) "A cancelled press submitted the password form."
    Test-ButtonGesture (Get-ChildById $dialog $Ids.IDCANCEL) "Password Cancel"
    Post-ControlKey (Get-InputState $dialog).Focus Escape
    Assert-UiTransition { -not $native::IsWindowVisible($dialog) -and $native::IsWindowEnabled($Frame) } "Escape did not dismiss the password dialog."
    Post-Command $Frame $Ids.ID_FILE_SAVE
    $dialog = Wait-TestDialog $ProcessId $Ids.IDC_PASSWORD1
    Test-EnterOnCancel $dialog $Frame
    Assert-True ((Get-EditText $Editor) -ceq $before) "Cancelling password creation changed the note."
}

function Test-PasswordDialogTheme {
    param(
        [string]$ThemeName,
        [int]$ThemeCommandId,
        [string]$ScreenshotPath
    )

    $themeExePath = Join-Path $resolvedOutputDir ("ui-functional-smoke-{0}-password-{1}.exe" -f $runId, $ThemeName.ToLowerInvariant())
    $themeProcess = $null
    try {
        Copy-Item -LiteralPath $resolvedExePath -Destination $themeExePath -Force
        $themeProcess = Start-Process -FilePath $themeExePath -PassThru -NoNewWindow
        $themeHwnd = Wait-MainWindow -Process $themeProcess
        Assert-True ($themeHwnd -ne [IntPtr]::Zero) "Password theme smoke main window was not detected for $ThemeName."
        Prepare-Window -Hwnd $themeHwnd
        Post-Command -Hwnd $themeHwnd -CommandId $ThemeCommandId
        Start-Sleep -Milliseconds 250
        Save-WindowShot $themeHwnd (Join-Path $resolvedOutputDir "$runId-editor-$ThemeName.png")
        Write-Diagnostics (Join-Path $resolvedOutputDir "$runId-$ThemeName.json") $themeHwnd $themeProcess.Id
        $themeEditor = Resolve-EditorHandleAndSetText -MainHwnd $themeHwnd -Text "password theme $ThemeName smoke $runId"
        Assert-True ($themeEditor -ne [IntPtr]::Zero) "Password theme smoke editor was not found for $ThemeName."
        $suffix = $ThemeName.ToLowerInvariant()
        $prefix = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-$suffix"
        $openKey = if ($ThemeName -eq "Light") { "Space" } else { "Return" }
        Test-FindInteraction $themeProcess.Id $themeHwnd $themeEditor $prefix $openKey
        Add-StepResult "find-interaction-$suffix" "passed" "Tab through Find, $openKey to open options, Down, two-stage Escape, focus return, nine cancelled presses and one Replace all on held Enter."
        Test-PaletteInteraction $themeProcess.Id $themeHwnd $prefix
        Add-StepResult "palette-interaction-$suffix" "passed" "Arrow and page navigation, empty state, cancelled press, Enter on Cancel and Escape."
        $original = Get-EditText $themeEditor
        $selection = Get-SelectionRange $themeEditor
        Assert-UiTransition { (Get-InputState $themeHwnd).Focus -eq $themeEditor } "The editor did not regain focus before testing tools."
        Test-MarkdownTools $themeProcess.Id $themeHwnd $themeEditor $prefix
        Add-StepResult "markdown-tools-$suffix" "passed" "F6, menus, pointer cancellation, Unicode headings, list continuation, Tab, task conversion and undo."
        Test-TableTools $themeProcess.Id $themeHwnd $themeEditor $prefix
        Test-WrappedTable $themeHwnd $themeEditor $prefix
        Add-StepResult "table-tools-$suffix" "passed" "Grid insert, Tab, selection, rows, columns, alignment, wrapping, zoom, visible borders and undo."
        Test-EditorSettings $themeProcess.Id $themeHwnd $themeEditor $prefix $suffix
        Add-StepResult "settings-$suffix" "passed" "Collapsed and expanded sections, theme, font, wrapping and toolbar changes, Escape, Apply and restoration."
        Set-EditorContent $themeEditor $original
        [void][LockNote2FunctionalSmokeNative]::SendMessageW($themeEditor, 0x00B1, [IntPtr]$selection[0], [IntPtr]$selection[1])
        Assert-True ((Get-EditText $themeEditor) -ceq $original -and (Get-InputState $themeHwnd).Focus -eq $themeEditor) "Tool tests did not restore the editor."
        Test-PasswordInteraction $themeProcess.Id $themeHwnd $themeEditor
        Add-StepResult "password-interaction-$suffix" "passed" "Tab, Space, Enter, independent masking on held Enter, cancelled presses and Escape preserved the note."
        Request-EditorClose $themeHwnd
        $notice = Wait-TestDialog $themeProcess.Id $Ids.IDC_NOTE_MESSAGE
        $cancel = Get-ChildById $notice $Ids.IDCANCEL
        Test-ButtonGesture $cancel "Save prompt cancel"
        # PrintWindow can return a black client area during the DWM opening animation.
        # Check the first painted frame, including in dark mode, which must not pass on black.
        $background = Wait-Until -PollMs 40 -Condition {
            Save-WindowShot $notice "$prefix-save.png"
            $shot = [Drawing.Bitmap]::new("$prefix-save.png")
            try {
                $sample = $shot.GetPixel(($shot.Width - (Get-DpiScaledPx $notice 12)), [int]($shot.Height / 2))
                if ($sample.R -or $sample.G -or $sample.B) { return $sample }
            } finally { $shot.Dispose() }
        }
        Assert-True ($null -ne $background) "Save prompt did not paint."
        Assert-True (($background.GetBrightness() -lt 0.5) -eq ($ThemeName -eq "Dark")) "Wrong save prompt theme."
        Post-Command $notice $Ids.IDCANCEL
        Assert-UiTransition { [LockNote2FunctionalSmokeNative]::IsWindowEnabled($themeHwnd) } "Cancel did not return to the editor."
        Add-StepResult "save-prompt-$suffix" "passed" "Verified prompt background, cancelled drag and return to editor."
        Post-Command -Hwnd $themeHwnd -CommandId $Ids.ID_FILE_SAVE
        [void](Enter-PasswordDialog -ProcessId $themeProcess.Id -Password "LockNote2ThemeSmoke!" -DualInput -ScreenshotPath $ScreenshotPath)
        Add-StepResult -Name ("password-dialog-{0}" -f $ThemeName.ToLowerInvariant()) -Status "passed" -Details "Password dialog uses an icon reveal button and renders in $ThemeName theme."
    }
    finally {
        Stop-ProcessSafe -Process $themeProcess
    }
}

$process = $null
$mainHwnd = [IntPtr]::Zero
$roundtripStatus = "skipped"
$roundtripDetails = ""

try {
    Write-Log "Starting functional UI smoke for $resolvedExePath"
    $editorCopy = Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-editor.exe"
    Copy-Item -LiteralPath $resolvedExePath -Destination $editorCopy
    $process = Start-Process -FilePath $editorCopy -PassThru -NoNewWindow
    $mainHwnd = Wait-MainWindow -Process $process
    Assert-True ($mainHwnd -ne [IntPtr]::Zero) "Main window was not detected."
    Prepare-Window -Hwnd $mainHwnd
    Save-WindowShot -Hwnd $mainHwnd -Path $mainShotPath
    Add-StepResult -Name "launch" -Status "passed" -Details ("hwnd=0x{0:X}" -f $mainHwnd.ToInt64())

    Post-Command $mainHwnd 0xE140
    $about = Wait-TestDialog $process.Id 1007
    Assert-True ((Get-EditText (Get-ChildById $about 1007)) -match 'Steganos') "Missing copyright in About."
    Save-WindowShot $about (Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-about.png")
    Test-ButtonGesture (Get-ChildById $about $Ids.IDC_VISIT_WEBSITE) "About website" -HoverOnly
    Test-ButtonGesture (Get-ChildById $about $Ids.IDOK) "About OK"
    Send-Command $about $Ids.IDOK
    Add-StepResult -Name "about" -Status "passed" -Details "Verified copyright in About."

    $editor = Resolve-EditorHandleAndSetText $mainHwnd 'Тест 🌊'
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($editor, 0x00B1, [IntPtr]0, [IntPtr]4)
    Send-Command $mainHwnd $Ids.ID_MARKDOWN_BOLD
    Assert-True ((Get-EditText $editor) -ceq '**Тест** 🌊') 'Bold failed on a Unicode selection.'
    Send-Command $mainHwnd $Ids.ID_MARKDOWN_ITALIC
    Assert-True ((Get-EditText $editor) -ceq '***Тест*** 🌊') 'Italic damaged bold.'
    Send-Command $mainHwnd $Ids.ID_MARKDOWN_ITALIC
    Send-Command $mainHwnd $Ids.ID_MARKDOWN_BOLD
    Assert-True ((Get-EditText $editor) -ceq 'Тест 🌊') 'Removing emphasis changed the original text.'
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($editor, 0x00B1, [IntPtr]4, [IntPtr]4)
    Send-Command $mainHwnd $Ids.ID_MARKDOWN_ITALIC
    $range = Get-SelectionRange $editor
    Assert-True ((Get-EditText $editor) -ceq 'Тест** 🌊' -and $range[0] -eq 5 -and $range[1] -eq 5) 'Missing caret inside empty emphasis.'
    Add-StepResult "formatting" "passed" "Toggled bold, italic and nested emphasis on Cyrillic text."

    $markdown = "# Север 🌊`r`n`r`n**École** and *italic*`r`n- [x] Done`r`n- [ ] Open`r`n`r`n[local label](https://example.invalid)`r`n![offline](file:///unused)`r`n==mark== ~~old~~ [[Note]]"
    # RichEdit selection offsets count one CR per paragraph. WM_GETTEXT returns CRLF.
    $liveEditor = Resolve-EditorHandleAndSetText $mainHwnd $markdown
    Assert-True ($editor -eq $liveEditor -and (Get-WindowClassName $editor) -eq 'RichEdit50W') "Markdown must use the live RichEdit editor."
    $positions = $markdown.Replace("`r`n", "`r")
    $word = 'École'
    $start = $positions.IndexOf($word, [StringComparison]::Ordinal)
    $end = $start + $word.Length
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($editor, 0x00B1, [IntPtr]$start, [IntPtr]$end)
    Send-Command $mainHwnd $Ids.ID_MARKDOWN_BOLD
    $plain = $markdown.Replace("**$word**", $word)
    Assert-True ([string]::Equals((Get-EditText $editor), $plain)) "Bold removed the wrong markers after a blank line."
    Send-Command $mainHwnd $Ids.ID_MARKDOWN_BOLD
    $range = Get-SelectionRange $editor
    Assert-True ($range[0] -eq $start -and $range[1] -eq $end) "Formatting changed the Unicode selection."
    Send-Command $mainHwnd $Ids.ID_MARKDOWN_STRIKE
    Assert-True ((Get-EditText $editor) -ceq $markdown.Replace($word, "~~$word~~")) "Strike changed adjacent bold markers."
    Send-Command $mainHwnd $Ids.ID_MARKDOWN_STRIKE
    $range = Get-SelectionRange $editor
    Assert-True ($range[0] -eq $start -and $range[1] -eq $end) "Strike lost the accented selection after emoji."
    Assert-True ([string]::Equals((Get-EditText $editor), $markdown)) "Live formatting altered Markdown source."

    # Move off the formatted heading and emphasis so the screenshot captures live styling.
    $caret = [IntPtr]$positions.Length
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($editor, 0x00B1, $caret, $caret)
    Send-Command $mainHwnd $Ids.ID_THEME_DARK
    # A theme refresh can consume the pending selection timer. Verify both native
    # status parts immediately afterwards, including the profile created on layout.
    $statusBar = Get-ChildById $mainHwnd 0xE801 # ATL_IDW_STATUS_BAR
    $lines = $positions.Split([char]13)
    $position = "{0}, {1}" -f $lines.Count, ($lines[-1].Length + 1)
    Assert-UiTransition {
        (Get-EditText $statusBar).EndsWith($position) -and
            ([LockNote2FunctionalSmokeNative]::SendMessageW($statusBar, 0x040C, [IntPtr]1, [IntPtr]0).ToInt32() -band 0xffff) -gt 0 # SB_GETTEXTLENGTHW
    } "Changing the theme left a stale caret position or an empty encryption profile."
    Add-StepResult "status-bar" "passed" "Both parts exposed text, including the expected position $position."
    $unexpectedDraft = Wait-Until -Timeout 5500 -PollMs 200 -Condition { [IO.File]::Exists("$editorCopy.recovery.ln2") }
    Assert-True (-not $unexpectedDraft) "An unprotected new note wrote a recovery file."
    Add-StepResult "no-unprotected-draft" "passed" "A new note without a password did not create a recovery file."
    Save-WindowShot $mainHwnd $markdownShotPath
    Assert-True ([IO.File]::Exists($markdownShotPath)) "Missing live Markdown screenshot."
    Send-Command $mainHwnd $Ids.ID_THEME_LIGHT
    Assert-True ((Get-ChildById $mainHwnd $Ids.IDC_NOTE_EDITOR) -eq $editor -and
        [LockNote2FunctionalSmokeNative]::IsWindowVisible($editor)) "Theme change replaced or hid the editor."
    Assert-True ([string]::Equals((Get-EditText $editor), $markdown)) "Theme change modified the raw Markdown."
    Add-StepResult "markdown" "passed" "One live RichEdit preserved Unicode, headings, tasks, emphasis, links and markers across themes."

    # A real character typed in a formerly hidden span must be undoable
    # without including the cosmetic changes or losing the source markers.
    $caret = [IntPtr]($start + 1)
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($editor, 0x00B1, $caret, $caret)
    Start-Sleep -Milliseconds 100
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($editor, 0x0102, [IntPtr]([int][char]'x'), [IntPtr]1)
    Start-Sleep -Milliseconds 180
    Assert-True ([string]::Equals((Get-EditText $editor), $markdown.Replace('École', 'Éxcole'))) "Typing damaged the formatted source."
    Send-Command $mainHwnd $Ids.ID_EDIT_UNDO
    Assert-True ([string]::Equals((Get-EditText $editor), $markdown)) "Undo failed to restore the Markdown source."
    Add-StepResult "live-edit-undo" "passed" "Typed in formatted text and undid the edit without losing punctuation."
    Send-Command $mainHwnd $Ids.ID_NOTE_REDO
    Assert-True ((Get-EditText $editor) -ceq $markdown.Replace('École', 'Éxcole')) "Redo lost the formatted edit."
    Send-Command $mainHwnd $Ids.ID_EDIT_UNDO
    $firstLine = '# ' + ('word ' * 180)
    $longNote = $firstLine + [Environment]::NewLine + '**Second**' + [Environment]::NewLine
    Set-EditorContent $editor $longNote
    $wrapped = Get-ControlState $editor 0x00BA # EM_GETLINECOUNT counts display lines.
    Send-Command $mainHwnd $Ids.ID_NOTE_WRAP
    Assert-True ($wrapped -gt 3 -and (Get-ControlState $editor 0x00BA) -eq 3) "Word wrap did not disable."
    Send-Command $mainHwnd $Ids.ID_NOTE_WRAP
    # Several increments make the reflow observable even when a whole word still fits at 110%.
    1..4 | ForEach-Object { Send-Command $mainHwnd $Ids.ID_NOTE_ZOOM_IN }
    Assert-True ((Get-ControlState $editor 0x00BA) -gt $wrapped) "Zoom did not enlarge the editor."
    Send-Command $mainHwnd $Ids.ID_NOTE_ZOOM_RESET
    Assert-True ((Get-ControlState $editor 0x00BA) -eq $wrapped) "Reset zoom did not restore the layout."
    Post-Command $mainHwnd $Ids.ID_NOTE_GOTO
    $goto = Wait-TestDialog $process.Id $Ids.IDC_GOTO_LINE
    $lineInput = Get-ChildById $goto $Ids.IDC_GOTO_LINE
    Set-WindowTextValue $lineInput "4"
    Post-Command $goto $Ids.IDOK
    Assert-True ([LockNote2FunctionalSmokeNative]::IsWindowVisible($goto) -and
        (Get-EditText (Get-ChildById $goto $Ids.IDC_GOTO_ERROR))) "Go to accepted a display line."
    Set-WindowTextValue $lineInput "2"
    Post-Command $goto $Ids.IDOK
    Assert-UiTransition {
        (Get-SelectionRange $editor)[0] -eq ($firstLine.Length + 1) -and (Get-EditText $statusBar).EndsWith("2, 1")
    } "Go to and the status bar disagree on wrapped lines."
    Assert-True ((Get-EditText $editor) -ceq $longNote) "Navigation or view changes altered the note."
    Send-Command $mainHwnd $Ids.ID_NOTE_DATE
    $dated = Get-EditText $editor
    Assert-True ($dated.Length -gt $longNote.Length -and $dated.Contains('**Second**')) "Time/date did not insert at the caret."
    Send-Command $mainHwnd $Ids.ID_EDIT_UNDO
    Assert-True ((Get-EditText $editor) -ceq $longNote) "Undo did not remove only the timestamp."
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($editor, 0x0102, [IntPtr]([int][char]'x'), [IntPtr]1)
    $branch = Get-EditText $editor
    Send-Command $mainHwnd $Ids.ID_NOTE_REDO
    Assert-True ($branch -cne $longNote -and (Get-EditText $editor) -ceq $branch) "New typing did not clear redo."
    Set-EditorContent $editor $markdown
    Add-StepResult "note-navigation" "passed" "Redo, date insertion, wrap, zoom and logical line navigation."

    Send-Command $mainHwnd $Ids.ID_EDIT_FIND
    $queryEdit = Get-ChildById $mainHwnd $Ids.FindPanelFindEdit
    Set-WindowTextValue $queryEdit "École"
    Send-Command $mainHwnd $Ids.FindPanelCloseButton
    Set-EditorContent $editor "First`r`nFirst"
    Send-Command $mainHwnd $Ids.ID_EDIT_REPLACE_PANEL
    $counter = Get-ChildById $mainHwnd $Ids.FindPanelStatus
    Assert-True ((Get-WindowTextValue $counter) -notmatch '^\d+/\d+$') "Stale count after reopening the panel."
    Set-WindowTextValue $queryEdit "First"
    Set-WindowTextValue (Get-ChildById $mainHwnd $Ids.FindPanelReplaceEdit) "Longer text"
    Send-Command $mainHwnd $Ids.FindPanelReplaceButton
    Assert-True ((Get-EditText $editor) -ceq "Longer text`r`nFirst") "Single replacement failed."
    Send-Command $mainHwnd $Ids.FindPanelCloseButton
    Add-StepResult "replace-one" "passed" "Reopening search refreshed the count and changed only one line."

    $longText = ("A line of text" + [Environment]::NewLine) * 200
    $editor = Resolve-EditorHandleAndSetText $mainHwnd $longText
    Assert-True (([LockNote2FunctionalSmokeNative]::GetWindowLongPtrW($editor, -16).ToInt64() -band 0x00200000) -ne 0) "Missing scrollbar for a long note."
    $documentText = "alpha beta alpha gamma beta alpha"
    $editorHwnd = Resolve-EditorHandleAndSetText -MainHwnd $mainHwnd -Text $documentText
    Assert-True ($editorHwnd -ne [IntPtr]::Zero) "Main editor edit control was not found."
    Assert-True ((Get-EditText -EditHwnd $editorHwnd) -eq $documentText) "Unable to set editor text."
    Assert-True (([LockNote2FunctionalSmokeNative]::GetWindowLongPtrW($editorHwnd, -16).ToInt64() -band 0x00200000) -eq 0) "Scrollbar did not disappear for a short note."
    Add-StepResult -Name "editor-text" -Status "passed" -Details "Inserted deterministic document text."

    Send-Command -Hwnd $mainHwnd -CommandId $Ids.ID_EDIT_FIND
    $findEdit = Wait-Until -Condition {
        $candidate = Get-ChildById -ParentHwnd $mainHwnd -Id $Ids.FindPanelFindEdit
        if ($candidate -ne [IntPtr]::Zero -and [LockNote2FunctionalSmokeNative]::IsWindowVisible($candidate)) { $candidate } else { $null }
    }
    Assert-True ($findEdit -ne $null) "Find panel edit control was not shown after Find command."
    $accessibleButtonIds = @(
        $Ids.FindPanelToggleButton,
        $Ids.FindPanelFindNextButton,
        $Ids.FindPanelFindPrevButton,
        $Ids.FindPanelOptionsButton,
        $Ids.FindPanelCloseButton
    )
    foreach ($buttonId in $accessibleButtonIds) {
        $buttonHwnd = Get-ChildById -ParentHwnd $mainHwnd -Id $buttonId
        Assert-True ($buttonHwnd -ne [IntPtr]::Zero) ("Find panel button 0x{0:X} was not found." -f $buttonId)
        $buttonName = Get-WindowTextValue -Hwnd $buttonHwnd
        Assert-True (-not [string]::IsNullOrWhiteSpace($buttonName)) ("Find panel button 0x{0:X} has no accessible name." -f $buttonId)
        Assert-True ($buttonName -notmatch "[\uE000-\uF8FF]") ("Find panel button 0x{0:X} exposes an icon glyph instead of an accessible name: $buttonName" -f $buttonId)
    }
    Add-StepResult -Name "find-panel-accessible-names" -Status "passed" -Details "Icon buttons expose text labels through WindowText."

    Post-Command -Hwnd $mainHwnd -CommandId $Ids.ID_VIEW_COMMAND_PALETTE
    $paletteDialog = Wait-Until -Condition {
        $script:ln2PaletteDialog = [IntPtr]::Zero
        [LockNote2FunctionalSmokeNative]::EnumWindows({
            param($hwnd, $lParam)
            [uint32]$ownerProcessId = 0
            [void][LockNote2FunctionalSmokeNative]::GetWindowThreadProcessId($hwnd, [ref]$ownerProcessId)
            if ($ownerProcessId -eq [uint32]$process.Id -and [LockNote2FunctionalSmokeNative]::IsWindowVisible($hwnd)) {
                $search = Get-ChildById -ParentHwnd $hwnd -Id $Ids.IDC_COMMAND_PALETTE_SEARCH
                if ($search -ne [IntPtr]::Zero) {
                    $script:ln2PaletteDialog = $hwnd
                    return $false
                }
            }
            return $true
        }, [IntPtr]::Zero) | Out-Null
        if ($script:ln2PaletteDialog -ne [IntPtr]::Zero) { $script:ln2PaletteDialog } else { $null }
    }
    Assert-True ($paletteDialog -ne $null) "Command palette dialog was not detected."
    $paletteSearch = Get-ChildById -ParentHwnd $paletteDialog -Id $Ids.IDC_COMMAND_PALETTE_SEARCH
    $paletteList = Get-ChildById -ParentHwnd $paletteDialog -Id $Ids.IDC_COMMAND_PALETTE_LIST
    $paletteStatus = Get-ChildById -ParentHwnd $paletteDialog -Id $Ids.IDC_COMMAND_PALETTE_STATUS
    Assert-True ($paletteSearch -ne [IntPtr]::Zero -and $paletteList -ne [IntPtr]::Zero -and $paletteStatus -ne [IntPtr]::Zero) "Command palette controls are incomplete."
    Set-WindowTextValue -Hwnd $paletteSearch -Text "theme"
    Assert-True (-not [string]::IsNullOrWhiteSpace((Get-WindowTextValue -Hwnd $paletteStatus))) "Command palette status label is empty."
    Send-Command -Hwnd $paletteDialog -CommandId $Ids.IDCANCEL
    Add-StepResult -Name "command-palette" -Status "passed" -Details "Searchable command palette opens and exposes search/list/status controls."

    Set-WindowTextValue -Hwnd $findEdit -Text "beta"
    Send-Command -Hwnd $mainHwnd -CommandId $Ids.ID_EDIT_FINDNEXT
    $selection = Get-SelectionRange -EditHwnd $editorHwnd
    Assert-True (($selection[1] -gt $selection[0]) -and ($documentText.Substring($selection[0], $selection[1] - $selection[0]) -eq "beta")) "Find next did not select 'beta'."
    $findStatus = Get-ChildById -ParentHwnd $mainHwnd -Id $Ids.FindPanelStatus
    Assert-True ($findStatus -ne [IntPtr]::Zero) "Find panel status label was not found."
    Assert-True ((Get-WindowTextValue -Hwnd $findStatus) -match '^\d+/\d+$') "Find panel status did not show a match counter."
    Save-WindowShot -Hwnd $mainHwnd -Path $findShotPath
    Add-StepResult -Name "find-panel" -Status "passed" -Details ("selection={0}..{1}" -f $selection[0], $selection[1])

    Set-WindowTextValue -Hwnd $findEdit -Text "omega"
    Send-Command -Hwnd $mainHwnd -CommandId $Ids.ID_EDIT_FINDNEXT
    Assert-True (-not [string]::IsNullOrWhiteSpace((Get-WindowTextValue -Hwnd $findStatus))) "Missing find term did not update inline no-match status."
    Set-WindowTextValue -Hwnd $findEdit -Text "beta"

    Send-Command -Hwnd $mainHwnd -CommandId $Ids.ID_EDIT_FINDPREVIOUS
    $prevSelection = Get-SelectionRange -EditHwnd $editorHwnd
    Assert-True ($prevSelection[1] -gt $prevSelection[0]) "Shift+F3/Find previous command left no active selection."
    Add-StepResult -Name "find-previous-command" -Status "passed" -Details ("selection={0}..{1}" -f $prevSelection[0], $prevSelection[1])

    Send-Command -Hwnd $mainHwnd -CommandId $Ids.ID_EDIT_REPLACE_PANEL
    $replaceEdit = Wait-Until -Condition {
        $candidate = Get-ChildById -ParentHwnd $mainHwnd -Id $Ids.FindPanelReplaceEdit
        if ($candidate -ne [IntPtr]::Zero -and [LockNote2FunctionalSmokeNative]::IsWindowVisible($candidate)) { $candidate } else { $null }
    }
    Assert-True ($replaceEdit -ne $null) "Replace panel edit control was not shown after Replace command."
    Set-WindowTextValue -Hwnd $findEdit -Text "beta"
    Set-WindowTextValue -Hwnd $replaceEdit -Text "DELTA"
    Send-Command -Hwnd $mainHwnd -CommandId $Ids.FindPanelReplaceAllButton
    $afterReplaceText = Get-EditText -EditHwnd $editorHwnd
    Assert-True ($afterReplaceText -eq "alpha DELTA alpha gamma DELTA alpha") "Replace all produced unexpected text: $afterReplaceText"
    Save-WindowShot -Hwnd $mainHwnd -Path $replaceShotPath
    Add-StepResult -Name "replace-panel" -Status "passed" -Details "Replace all changed both matches."

    Set-EditorContent -Hwnd $editorHwnd -Text "Поиск ПОИСК École"
    Set-WindowTextValue -Hwnd $findEdit -Text "поиск"
    Send-Command -Hwnd $mainHwnd -CommandId $Ids.ID_EDIT_FINDNEXT
    $selection = Get-SelectionRange -EditHwnd $editorHwnd
    Assert-True (($selection[1] - $selection[0]) -eq 5) "Mixed case Cyrillic search failed."
    Assert-True ((Get-WindowTextValue -Hwnd $findStatus) -match '^[12]/2$') "Cyrillic match count is inconsistent."
    Set-WindowTextValue -Hwnd $replaceEdit -Text "Да"
    Send-Command -Hwnd $mainHwnd -CommandId $Ids.FindPanelReplaceAllButton
    Assert-True ((Get-EditText -EditHwnd $editorHwnd) -ceq "Да Да École") "Mixed case Cyrillic replacement failed."
    Add-StepResult -Name "unicode-search" -Status "passed" -Details "Cyrillic search, count and replacement agree."

    Write-Diagnostics -Path $diagPath -RootHwnd $mainHwnd -ProcessId $process.Id -Extra @{ phase = "functional"; editor = ("0x{0:X}" -f $editorHwnd.ToInt64()) }

    Request-EditorClose $mainHwnd
    $prompt = Wait-TestDialog $process.Id 6
    Post-Command $prompt 2
    Assert-True (-not $process.HasExited -and (Get-EditText $editorHwnd) -ceq "Да Да École") "Cancel lost edits."
    Request-EditorClose $mainHwnd
    Post-Command (Wait-TestDialog $process.Id 6) 7
    Assert-True ($process.WaitForExit(5000)) "Discard failed to close editor."
    Assert-True ((Get-FileHash $editorCopy).Hash -eq (Get-FileHash $resolvedExePath).Hash) "Discard changed the original."
    Add-StepResult -Name "cancel-discard" -Status "passed" -Details "Cancel preserved edits and discard left EXE unchanged."
    $process = $null

    Test-PasswordDialogTheme -ThemeName "Light" -ThemeCommandId $Ids.ID_THEME_LIGHT -ScreenshotPath $passwordLightShotPath
    Test-PasswordDialogTheme -ThemeName "Dark" -ThemeCommandId $Ids.ID_THEME_DARK -ScreenshotPath $passwordDarkShotPath

    if ($SkipRoundtrip) {
        $roundtripDetails = "Skipped by -SkipRoundtrip."
        Add-StepResult -Name "roundtrip" -Status "skipped" -Details $roundtripDetails
    }
    else {
        $saveProcess = $null
        $openProcess = $null
        try {
            Copy-Item -LiteralPath $resolvedExePath -Destination $roundtripExePath -Force
            $initialWriteTime = (Get-Item -LiteralPath $roundtripExePath).LastWriteTimeUtc
            $labels = (& "$PSScriptRoot\check-resource-text.ps1" -PassThru).Blocks
            $ru = $labels["LANG_RUSSIAN, SUBLANG_DEFAULT"]
            $roundtripPassword = "LockNote2Smoke!"
            $roundtripText = "# Заметка é $runId`r`n`r`n**abc** A0O1lI ☑"

            $saveProcess = Start-Process -FilePath $roundtripExePath -PassThru -NoNewWindow
            $saveHwnd = Wait-MainWindow -Process $saveProcess
            Assert-True ($saveHwnd -ne [IntPtr]::Zero) "Roundtrip save main window was not detected."
            Prepare-Window -Hwnd $saveHwnd
            $saveEditor = Resolve-EditorHandleAndSetText -MainHwnd $saveHwnd -Text $roundtripText
            Assert-True ($saveEditor -ne [IntPtr]::Zero) "Roundtrip save editor was not found."
            Send-Command $saveHwnd 25 # LANG_RUSSIAN
            Send-Command $saveHwnd $Ids.ID_THEME_DARK
            Post-Command -Hwnd $saveHwnd -CommandId $Ids.ID_FILE_SAVE
            [void](Enter-PasswordDialog -ProcessId $saveProcess.Id -Password $roundtripPassword -DualInput)
            $changed = Wait-Until -Timeout 12000 -PollMs 300 -Condition {
                try {
                    $item = Get-Item -LiteralPath $roundtripExePath -ErrorAction Stop
                    if ($item.LastWriteTimeUtc -gt $initialWriteTime) { return $true }
                }
                catch {}
                return $null
            }
            Assert-True ($changed -and -not $saveProcess.HasExited) "Save did not update the EXE while the editor was open."
            $saveProcess.Kill()
            Assert-True ($saveProcess.WaitForExit(4000)) "Saved editor did not exit after termination."
            Test-NoteUpgrade $editorCopy $roundtripExePath $roundtripPassword $roundtripText
            $openProcess = Start-Process -FilePath $roundtripExePath -PassThru -NoNewWindow
            $unlock = Wait-TestDialog $openProcess.Id $Ids.IDC_PASSWORD1
            Assert-True ((Get-EditText (Get-ChildById $unlock $Ids.IDC_INFOTEXT)) -ceq $ru.IDS_ENTER_PASSWORD -and
                (Get-WindowTextValue (Get-ChildById $unlock $Ids.IDOK)) -ceq $ru.IDS_PASSWORD_OPEN_ACTION) "Unlock did not use the saved language or action."
            Save-WindowShot $unlock (Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-unlock.png")
            Add-StepResult "unlock-language" "passed" "First prompt uses the note language before the editor opens."
            [void](Enter-PasswordDialog -ProcessId $openProcess.Id -Password $roundtripPassword)
            $openHwnd = Wait-MainWindow -Process $openProcess
            Assert-True ($openHwnd -ne [IntPtr]::Zero) "Roundtrip reopen main window was not detected after password entry."
            Prepare-Window -Hwnd $openHwnd
            $openEditor = Resolve-EditorHandleByExpectedText -MainHwnd $openHwnd -ExpectedText $roundtripText
            $reopenedText = Get-EditText -EditHwnd $openEditor
            Assert-True ($reopenedText -eq $roundtripText) "Roundtrip text mismatch. Expected '$roundtripText', got '$reopenedText'."
            Save-WindowShot $openHwnd (Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-long-name.png")
            $secondText = "Сохранение при закрытии $runId"
            Set-EditorContent $openEditor $secondText
            $savedHash = (Get-FileHash $roundtripExePath).Hash
            $guard = [IO.File]::Open($roundtripExePath, 'Open', 'Read', 'Read')
            try {
                Request-EditorClose $openHwnd
                Post-Command (Wait-TestDialog $openProcess.Id 6) 6
                $errorDialog = Wait-TestDialog $openProcess.Id 0
                Assert-True ((Get-ChildById $errorDialog 6) -eq [IntPtr]::Zero) "Close question did not advance to the error."
                Request-EditorClose $errorDialog
                Start-Sleep -Milliseconds 300
                Assert-True (-not $openProcess.HasExited -and (Get-EditText $openEditor) -ceq $secondText) "Save error lost the editor."
                Assert-True ((Get-FileHash $roundtripExePath).Hash -eq $savedHash) "Failed save changed the original."
            }
            finally { $guard.Dispose() }
            Add-StepResult -Name "blocked-save" -Status "passed" -Details "Sharing violation left both versions intact."
            $beforeTemps = @(Get-ChildItem -LiteralPath $resolvedOutputDir -Filter '*.tmp' | ForEach-Object Name)
            Send-Command $openHwnd $Ids.ID_FILE_SAVE
            Assert-True ((Get-FileHash $roundtripExePath).Hash -ne $savedHash) "Save retry did not commit."
            $secondText += " #2"
            Set-EditorContent $openEditor $secondText
            Request-EditorClose $openHwnd
            Post-Command (Wait-TestDialog $openProcess.Id 6) 6
            Assert-True ($openProcess.WaitForExit(8000)) "Save on close failed."
            $clean = Wait-Until -Condition {
                @(Get-ChildItem -LiteralPath $resolvedOutputDir -Filter '*.tmp' | Where-Object { $_.Name -notin $beforeTemps }).Count -eq 0
            }
            Assert-True ($clean -eq $true) "Normal exit left a retired image."
            $openProcess = Start-Process -FilePath $roundtripExePath -PassThru -NoNewWindow
            [void](Enter-PasswordDialog -ProcessId $openProcess.Id -Password $roundtripPassword)
            $openHwnd = Wait-MainWindow -Process $openProcess
            $openEditor = Resolve-EditorHandleByExpectedText $openHwnd $secondText
            Assert-True ((Get-EditText $openEditor) -ceq $secondText) "Save on close did not persist the last edit."
            Post-Command $openHwnd 32775
            $currentPrompt = Wait-TestDialog $openProcess.Id $Ids.IDC_PASSWORD1
            Assert-True ((Get-EditText (Get-ChildById $currentPrompt $Ids.IDC_INFOTEXT)) -ceq "Текущий пароль" -and
                (Get-WindowTextValue (Get-ChildById $currentPrompt $Ids.IDOK)) -ceq "Продолжить") "Changing the password showed the wrong prompt or action."
            [void](Enter-PasswordDialog -ProcessId $openProcess.Id -Password $roundtripPassword)
            $roundtripPassword = "ChangedDummy!"
            [void](Enter-PasswordDialog -ProcessId $openProcess.Id -Password $roundtripPassword -DualInput)
            Request-EditorClose (Wait-TestDialog $openProcess.Id 0)
            Start-Sleep -Milliseconds 250
            Send-Command $openHwnd $Ids.ID_FILE_SAVE
            Request-EditorClose $openHwnd
            Assert-True ($openProcess.WaitForExit(5000)) "Password-only edit failed to save."
            $openProcess = Start-Process -FilePath $roundtripExePath -PassThru -NoNewWindow
            [void](Enter-PasswordDialog -ProcessId $openProcess.Id -Password $roundtripPassword)
            $openHwnd = Wait-MainWindow -Process $openProcess
            $openEditor = Resolve-EditorHandleByExpectedText $openHwnd $secondText
            Assert-True ((Get-EditText $openEditor) -ceq $secondText) "Reopening after a password-only edit failed."
            Add-StepResult -Name "password-change" -Status "passed" -Details "Changed the password without editing text."
            Add-StepResult -Name "save-on-close" -Status "passed" -Details "Retry, repeated save, cleanup and reopen verified."

            $modernPath = Join-Path $resolvedOutputDir "Заметка $runId.ln2"
            $exeHash = (Get-FileHash $roundtripExePath).Hash
            Post-Command $openHwnd 0xE104
            Submit-NoteFile $openProcess.Id $modernPath
            [void](Enter-PasswordDialog -ProcessId $openProcess.Id -Password $roundtripPassword -DualInput)
            Assert-True ((Wait-Until -Condition {Test-Path -LiteralPath $modernPath}) -eq $true) "Missing .ln2 copy."
            Request-EditorClose $openHwnd
            Assert-True ($openProcess.WaitForExit(5000)) "Unmodified EXE did not close."
            Assert-True ((Get-FileHash $roundtripExePath).Hash -eq $exeHash) "Save a Copy changed the current EXE."
            $openProcess = Start-Process -FilePath $editorCopy -ArgumentList ('"' + $modernPath + '"') -PassThru -NoNewWindow
            [void](Enter-PasswordDialog -ProcessId $openProcess.Id -Password $roundtripPassword)
            $openHwnd = Wait-MainWindow -Process $openProcess
            $openEditor = Resolve-EditorHandleByExpectedText $openHwnd $secondText
            Assert-True ((Get-EditText $openEditor) -ceq $secondText) "Incorrect text in .ln2 copy."
            Set-EditorContent $openEditor "Edited .ln2"
            Send-Command $openHwnd $Ids.ID_FILE_SAVE
            Request-EditorClose $openHwnd
            Assert-True ($openProcess.WaitForExit(5000)) "Changed .ln2 did not close."
            $openProcess = Start-Process -FilePath $editorCopy -ArgumentList ('"' + $modernPath + '"') -PassThru -NoNewWindow
            [void](Enter-PasswordDialog -ProcessId $openProcess.Id -Password $roundtripPassword)
            $openHwnd = Wait-MainWindow -Process $openProcess
            $openEditor = Resolve-EditorHandleByExpectedText $openHwnd "Edited .ln2"
            Assert-True ((Get-EditText $openEditor) -ceq "Edited .ln2") "Changes to .ln2 did not persist."
            Assert-True ((Get-FileHash $editorCopy).Hash -eq (Get-FileHash $resolvedExePath).Hash) "Editing .ln2 modified the application."
            $ln2Hash = (Get-FileHash -LiteralPath $modernPath).Hash
            $draftPath = "$modernPath.recovery.ln2"
            $latestText = "{\rtf1 literal}`r`n$markdown"
            Set-EditorContent $openEditor 'First checkpoint'
            Assert-True ((Wait-Until -Condition { [IO.File]::Exists($draftPath) }) -eq $true) "No separate LN2 checkpoint."
            $firstHash = (Get-FileHash -LiteralPath $draftPath).Hash
            $blockedDraft = [IO.File]::Open($draftPath, 'Open', 'Read', 'Read')
            try {
                Set-EditorContent $openEditor $latestText
                Assert-True ([string]::Equals((Get-EditText $openEditor), $latestText)) "Literal text was interpreted as RTF during input."
                $warning = Wait-TestDialog $openProcess.Id 0
                Assert-True ((Get-ChildById $warning $Ids.IDYES) -eq [IntPtr]::Zero) "Expected a draft write warning."
                Assert-True ((Get-FileHash -LiteralPath $draftPath).Hash -eq $firstHash) "Failed checkpoint damaged the previous one."
            }
            finally { $blockedDraft.Dispose() }
            Request-EditorClose $warning
            Assert-True ((Wait-Until -Condition { [IO.File]::Exists($draftPath) -and (Get-FileHash -LiteralPath $draftPath).Hash -ne $firstHash }) -eq $true) "Second LN2 checkpoint missing."
            $openProcess.Kill()
            Assert-True ($openProcess.WaitForExit(5000)) "LN2 process did not terminate."
            $openProcess = Start-Process -FilePath $editorCopy -ArgumentList ('"' + $modernPath + '"') -PassThru -NoNewWindow
            [void](Enter-PasswordDialog -ProcessId $openProcess.Id -Password $roundtripPassword)
            Post-Command (Wait-TestDialog $openProcess.Id $Ids.IDYES) $Ids.IDYES
            $openHwnd = Wait-MainWindow -Process $openProcess
            $openEditor = Resolve-EditorHandleByExpectedText $openHwnd $latestText
            Assert-True ([string]::Equals((Get-EditText $openEditor), $latestText)) "Did not restore literal RTF-like Markdown."
            Assert-True ((Get-FileHash -LiteralPath $modernPath).Hash -eq $ln2Hash) "Restoring changed the saved LN2."
            Request-EditorClose $openHwnd
            Post-Command (Wait-TestDialog $openProcess.Id $Ids.IDYES) $Ids.IDNO
            Assert-True ($openProcess.WaitForExit(5000) -and -not [IO.File]::Exists($draftPath)) "Discard left the LN2 checkpoint."
            Assert-True ((Get-FileHash -LiteralPath $modernPath).Hash -eq $ln2Hash) "Discard changed the saved LN2."
            Add-StepResult "ln2-recovery" "passed" "Restored the latest of two checkpoints and discarded without changing the LN2 file."
            Add-StepResult -Name "ln2-copy" -Status "passed" -Details "Saved an optional copy, edited and reopened it independently."

            Test-CrashRecovery $roundtripExePath $roundtripPassword $secondText $markdown
            $roundtripStatus = "passed"
            $roundtripDetails = "Saved and reopened copied EXE with password."
            Add-StepResult -Name "roundtrip" -Status "passed" -Details $roundtripDetails
        }
        catch {
            $roundtripStatus = if ($AllowPartial) { "partial" } else { "failed" }
            $roundtripDetails = $_.Exception.Message
            Add-StepResult -Name "roundtrip" -Status $roundtripStatus -Details $roundtripDetails
            $diagProcess = if ($openProcess -ne $null -and -not $openProcess.HasExited) { $openProcess } elseif ($saveProcess -ne $null -and -not $saveProcess.HasExited) { $saveProcess } else { $null }
            $diagProcessId = if ($diagProcess -ne $null) { $diagProcess.Id } else { 0 }
            $diagRootHwnd = if ($diagProcess -ne $null) { Get-ProcessMainWindow -Process $diagProcess } else { [IntPtr]::Zero }
            Write-Diagnostics -Path (Join-Path $resolvedOutputDir "ui-functional-smoke-$runId-roundtrip-diagnostics.json") -RootHwnd $diagRootHwnd -ProcessId $diagProcessId -Extra @{ phase = "roundtrip"; error = $roundtripDetails }
            Stop-ProcessSafe -Process $openProcess
            Stop-ProcessSafe -Process $saveProcess
            if (-not $AllowPartial) {
                throw
            }
        }
        finally {
            Stop-ProcessSafe -Process $saveProcess
            Stop-ProcessSafe -Process $openProcess
        }
    }

    $passed = -not ($steps | Where-Object { $_.status -eq "failed" })
    $summary = [ordered]@{
        passed = $passed
        allow_partial = [bool]$AllowPartial
        exe = $resolvedExePath
        output_dir = $resolvedOutputDir
        log = $logPath
        diagnostics = $diagPath
        screenshots = @($mainShotPath, $markdownShotPath, $findShotPath, $replaceShotPath, $passwordLightShotPath, $passwordDarkShotPath) + $interactionShots.ToArray()
        roundtrip_exe = if (Test-Path -LiteralPath $roundtripExePath) { $roundtripExePath } else { $null }
        roundtrip_status = $roundtripStatus
        steps = $steps.ToArray()
    }
    $summary | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $summaryPath -Encoding UTF8
    Write-Output ($summary | ConvertTo-Json -Compress -Depth 8)

    if (-not $passed) {
        exit 1
    }
}
catch {
    if ($mainHwnd -ne [IntPtr]::Zero -or $process -ne $null) {
        $pidForDiag = if ($process -ne $null) { $process.Id } else { 0 }
        Write-Diagnostics -Path $diagPath -RootHwnd $mainHwnd -ProcessId $pidForDiag -Extra @{ phase = "catch"; error = $_.Exception.Message }
    }

    $summary = [ordered]@{
        passed = $false
        allow_partial = [bool]$AllowPartial
        exe = $resolvedExePath
        output_dir = $resolvedOutputDir
        log = $logPath
        diagnostics = $diagPath
        screenshots = @($mainShotPath, $markdownShotPath, $findShotPath, $replaceShotPath, $passwordLightShotPath, $passwordDarkShotPath) + $interactionShots.ToArray()
        error = $_.Exception.Message
        steps = $steps.ToArray()
    }
    $summary | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $summaryPath -Encoding UTF8
    Write-Output ($summary | ConvertTo-Json -Compress -Depth 8)
    exit 1
}
finally {
    Stop-ProcessSafe -Process $process
}
