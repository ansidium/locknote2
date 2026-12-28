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

    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr hWndParent, EnumWindowsProc lpEnumFunc, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc lpEnumFunc, IntPtr lParam);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint lpdwProcessId);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr hWnd, IntPtr hWndInsertAfter, int X, int Y, int cx, int cy, uint uFlags);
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
    IDC_PASSWORD_SHOW = 1008
    IDC_PASSWORD_STATUS = 1009
    IDC_PASSWORD_CAPS = 1010
    IDC_PASSWORD_SHOW2 = 1015
    IDC_COMMAND_PALETTE_SEARCH = 1011
    IDC_COMMAND_PALETTE_LIST = 1012
    IDC_COMMAND_PALETTE_STATUS = 1013
    ID_FILE_SAVE = 57603
    ID_EDIT_UNDO = 0xE12B
    ID_EDIT_FIND = 57636
    ID_EDIT_FINDNEXT = 32780
    ID_EDIT_FINDPREVIOUS = 32801
    ID_EDIT_REPLACE_PANEL = 32802
    ID_VIEW_COMMAND_PALETTE = 32803
    ID_MARKDOWN_BOLD = 32805
    ID_MARKDOWN_ITALIC = 32806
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
    Assert-True $inside ("{0} is outside password dialog bounds. dialog={1}; child={2}" -f $Name, (Format-RectValue $dialogRect), (Format-RectValue $childRect))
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
    $iconLeftTolerance = Get-DpiScaledPx -Hwnd $dialog -Value 8
    $iconRightTolerance = Get-DpiScaledPx -Hwnd $dialog -Value 62
    $iconVerticalTolerance = Get-DpiScaledPx -Hwnd $dialog -Value 3
    Assert-True ($showRect.Left -ge ($passwordRect.Right - $iconLeftTolerance) -and $showRect.Right -le ($passwordRect.Right + $iconRightTolerance)) ("Show password icon is not positioned in the reserved slot at the right side of the password field. password={0}; icon={1}" -f (Format-RectValue $passwordRect), (Format-RectValue $showRect))
    Assert-True ($showRect.Top -ge ($passwordRect.Top - $iconVerticalTolerance) -and $showRect.Bottom -le ($passwordRect.Bottom + $iconVerticalTolerance)) ("Show password icon is not vertically aligned with the password field. password={0}; icon={1}" -f (Format-RectValue $passwordRect), (Format-RectValue $showRect))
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
        Assert-True ($show2Rect.Left -ge ($password2Rect.Right - $iconLeftTolerance) -and $show2Rect.Right -le ($password2Rect.Right + $iconRightTolerance)) ("Repeated password show icon is not positioned in the reserved slot at the right side of the field. password={0}; icon={1}" -f (Format-RectValue $password2Rect), (Format-RectValue $show2Rect))
        Assert-True ($show2Rect.Top -ge ($password2Rect.Top - $iconVerticalTolerance) -and $show2Rect.Bottom -le ($password2Rect.Bottom + $iconVerticalTolerance)) ("Repeated password show icon is not vertically aligned with the password field. password={0}; icon={1}" -f (Format-RectValue $password2Rect), (Format-RectValue $show2Rect))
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
    param([int]$ProcessId, [int]$ControlId)
    $found = Wait-Until -Condition {
        $script:activeDialog = [IntPtr]::Zero
        [LockNote2FunctionalSmokeNative]::EnumWindows({
            param($hwnd, $lParam)
            [uint32]$owner = 0
            [void][LockNote2FunctionalSmokeNative]::GetWindowThreadProcessId($hwnd, [ref]$owner)
            if ($owner -eq $ProcessId -and [LockNote2FunctionalSmokeNative]::IsWindowVisible($hwnd) -and
                (Get-WindowClassName $hwnd) -eq "#32770" -and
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
    Assert-True ([string]::Equals((Get-EditText $editor), $markdown)) "Live formatting altered Markdown source."

    # Move off the formatted heading and emphasis so the screenshot captures live styling.
    $caret = [IntPtr]$positions.Length
    [void][LockNote2FunctionalSmokeNative]::SendMessageW($editor, 0x00B1, $caret, $caret)
    Send-Command $mainHwnd $Ids.ID_THEME_DARK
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
            $openProcess = Start-Process -FilePath $roundtripExePath -PassThru -NoNewWindow
            $unlock = Wait-TestDialog $openProcess.Id $Ids.IDC_PASSWORD1
            Assert-True ((Get-EditText (Get-ChildById $unlock 1003)) -match 'пароль') "Unlock did not use the saved language."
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
            $copyDialog = Wait-TestDialog $openProcess.Id 1
            $fileName = Get-ChildById $copyDialog 1148
            if ($fileName -eq [IntPtr]::Zero) { $fileName = Get-ChildById $copyDialog 1152 }
            Assert-True ($fileName -ne [IntPtr]::Zero) "File name control missing."
            Set-WindowTextValue $fileName $modernPath
            Post-Command $copyDialog 1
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
        screenshots = @($mainShotPath, $markdownShotPath, $findShotPath, $replaceShotPath, $passwordLightShotPath, $passwordDarkShotPath)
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
        screenshots = @($mainShotPath, $markdownShotPath, $findShotPath, $replaceShotPath, $passwordLightShotPath, $passwordDarkShotPath)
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
