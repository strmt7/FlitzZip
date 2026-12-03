# Public Windows accessibility and byte comparisons for the packaged restore scenario.
$ErrorActionPreference = 'Stop'

# Include the independent MSAA tree when diagnosing a native UI Automation failure.
function Initialize-GuiRestoreClient {
    Add-Type -AssemblyName UIAutomationClient
    Add-Type -AssemblyName UIAutomationTypes
    Add-Type -AssemblyName Accessibility
    if ('FlitzZip.Smoke.RestoreClient' -as [type]) { return }
    Add-Type -Namespace FlitzZip.Smoke -Name RestoreClient -ReferencedAssemblies ([Accessibility.IAccessible].Assembly.Location) -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("oleacc.dll")]
private static extern int AccessibleObjectFromWindow(System.IntPtr window, uint id, ref System.Guid iid,
    [System.Runtime.InteropServices.MarshalAs(System.Runtime.InteropServices.UnmanagedType.Interface)] out Accessibility.IAccessible result);

private static Accessibility.IAccessible Open(System.IntPtr window) {
    var iid = typeof(Accessibility.IAccessible).GUID;
    Accessibility.IAccessible result;
    System.Runtime.InteropServices.Marshal.ThrowExceptionForHR(AccessibleObjectFromWindow(window, 0xFFFFFFFCu, ref iid, out result));
    return result;
}

public static string Describe(System.IntPtr window) {
    var client = Open(window);
    try {
        var summary = new System.Text.StringBuilder(client.get_accName(0));
        int count = client.accChildCount;
        summary.AppendFormat(" ({0} children)", count);
        for (int id = 1; id <= System.Math.Min(count, 5); ++id) summary.Append(" | ").Append(client.get_accName(id));
        return summary.ToString();
    } finally { System.Runtime.InteropServices.Marshal.ReleaseComObject(client); }
}

'@
}

# Read the public UI Automation tree from the separate smoke process. The archive fixture has one member.
function Wait-GuiPreviewElement {
    param([IntPtr]$Handle, [string]$Name, [string]$Member, [string]$DestinationState, [string]$MatchingFile, [switch]$Button,
          [bool]$Enabled, [string]$HelpText)
    $deadline = [DateTime]::UtcNow.AddSeconds(15)
    $lastNames = @()
    do {
        try {
            $root = [Windows.Automation.AutomationElement]::FromHandle($Handle)
            $elements = $root.FindAll([Windows.Automation.TreeScope]::Subtree, [Windows.Automation.Condition]::TrueCondition)
            $lastNames = [Collections.Generic.List[string]]::new()
            foreach ($element in $elements) {
                if ($Button -and $element.Current.ControlType -ne [Windows.Automation.ControlType]::Button) { continue }
                $label = $element.Current.Name
                $lastNames.Add($label)
                if ($PSBoundParameters.ContainsKey('Enabled') -and $element.Current.IsEnabled -ne $Enabled) { continue }
                if ($HelpText -and $element.Current.HelpText -ne $HelpText) { continue }
                if (($Name -and $label -ceq $Name) -or ($Name -eq 'Destination' -and $label -and $label.StartsWith('Destination: ')) -or ($MatchingFile -and $label -and $label.Contains('1 existing file') -and
                    $label.IndexOf($MatchingFile, [StringComparison]::OrdinalIgnoreCase) -ge 0) -or ($Member -and $label -and
                    $label.Contains("$Member  /  File  /  ") -and $label.EndsWith("  /  $DestinationState"))) {
                    return $element
                }
            }
        } catch [Windows.Automation.ElementNotAvailableException] {
            # The page transition disconnected the previous element. Reacquire the current tree.
            $lastNames = @('previous view disconnected')
        }
        Start-Sleep -Milliseconds 80
    } while ([DateTime]::UtcNow -lt $deadline)
    $native = [FlitzZip.Smoke.RestoreClient]::Describe($Handle)
    throw "Accessible element '$Name$Member$MatchingFile $DestinationState' was missing. UI Automation: $($lastNames -join ', '). MSAA: $native"
}

# Invoke a named, enabled button through the packaged window's UI Automation provider.
function Invoke-GuiRestoreButton {
    param([IntPtr]$Handle, [string]$Name)
    $button = Wait-GuiPreviewElement -Handle $Handle -Name $Name -Button
    $invoke = $null
    if (-not $button.Current.IsEnabled -or
        -not $button.TryGetCurrentPattern([Windows.Automation.InvokePattern]::Pattern, [ref]$invoke)) {
        throw "UI Automation did not expose an enabled '$Name' button with Invoke."
    }
    $invoke.Invoke()
}

# Purpose: Verify the packaged encoding field remains discoverable when the checked archives use declared names.
# Inputs: An Extract window with an empty selection or a ZIP. Outputs: Requires disabled native combo geometry.
function Assert-GuiNameEncodingUnavailable {
    param([IntPtr]$Handle)
    $field = Wait-GuiPreviewElement -Handle $Handle -Name 'Member name encoding'
    if ($field.Current.ControlType -ne [Windows.Automation.ControlType]::ComboBox -or
        $field.Current.IsEnabled -or $field.Current.IsKeyboardFocusable -or $field.Current.BoundingRectangle.IsEmpty) {
        throw 'Member name encoding must be a visible unavailable combo box for this selection.'
    }
}

# Exercise the packaged combo box across two changes and return to the default-Cancel recovery workflow.
function Test-GuiOverwritePolicy {
    param([IntPtr]$Handle)
    $field = Wait-GuiPreviewElement -Handle $Handle -Name 'Overwrite policy'
    if ($field.Current.ControlType -ne [Windows.Automation.ControlType]::ComboBox) {
        throw 'Overwrite policy must be a Windows combo box.'
    }
    $expand = $field.GetCurrentPattern([Windows.Automation.ExpandCollapsePattern]::Pattern)
    $selection = $field.GetCurrentPattern([Windows.Automation.SelectionPattern]::Pattern)
    $initial = @($selection.Current.GetSelection())
    if ($initial.Count -ne 1 -or $initial[0].Current.Name -cne 'Ask before overwriting') {
        throw 'The packaged profile did not start with the expected overwrite policy.'
    }
    foreach ($name in @('Overwrite without asking', 'Ask before overwriting')) {
        $expand.Expand()
        $condition = [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::NameProperty, $name)
        $deadline = [DateTime]::UtcNow.AddSeconds(5)
        do {
            $item = $field.FindFirst([Windows.Automation.TreeScope]::Children, $condition)
            if ($item) { break }
            Start-Sleep -Milliseconds 50
        } while ([DateTime]::UtcNow -lt $deadline)
        if (-not $item -or $item.Current.BoundingRectangle.IsEmpty) { throw "Missing expanded option '$name'." }
        $choice = $item.GetCurrentPattern([Windows.Automation.SelectionItemPattern]::Pattern)
        if (-not $field.Equals($choice.Current.SelectionContainer)) { throw "Wrong selection container for '$name'." }
        $choice.Select()
        $deadline = [DateTime]::UtcNow.AddSeconds(5)
        do {
            $current = @($selection.Current.GetSelection())
            if ($current.Count -eq 1 -and $current[0].Current.Name -ceq $name -and
                $expand.Current.ExpandCollapseState -eq [Windows.Automation.ExpandCollapseState]::Collapsed) { break }
            if ([DateTime]::UtcNow -ge $deadline) { throw "The field did not retain '$name' after closing." }
            Start-Sleep -Milliseconds 50
        } while ($true)
    }
    Write-Information 'UI Automation selected both overwrite policies on the packaged Extract page.' -InformationAction Continue
}

# Require both controls to expose the same live reason through the separate Windows automation client.
function Assert-GuiRestoreActionsBlocked {
    param([IntPtr]$Handle, [string]$HelpText)
    Initialize-GuiRestoreClient
    foreach ($name in @('Preview', 'Start')) {
        [void](Wait-GuiPreviewElement -Handle $Handle -Name $name -Button -Enabled $false -HelpText $HelpText)
    }
}

# Lose a second checked archive after accepting it through the real file picker. An explicit uncheck admits the first.
function Test-GuiMissingRestoreInput {
    param([IntPtr]$Handle, [int]$ProcessId, [string]$Archive, [scriptblock]$OpenButton,
          [string]$ScreenshotPath, [hashtable]$CaptureSize)
    $peer = Join-Path ([IO.Path]::GetDirectoryName($Archive)) ('restore-peer-' + [Guid]::NewGuid().ToString('N') + [IO.Path]::GetExtension($Archive))
    $offline = $peer + '.offline'
    [IO.File]::Copy($Archive, $peer)
    try {
        Invoke-GuiRestoreButton -Handle $Handle -Name 'Queue'
        Invoke-NativePickerSelection -Handle $Handle -ProcessId $ProcessId -Selection $peer -OpenButton $OpenButton
        Invoke-GuiRestoreButton -Handle $Handle -Name 'Extract'
        [void](Wait-GuiPreviewElement -Handle $Handle -Name 'Start' -Button -Enabled $true)
        [IO.File]::Move($peer, $offline)
        $reason = 'Missing archive "' + $peer + '". Restore it or uncheck it in Queue.'
        Assert-GuiRestoreActionsBlocked -Handle $Handle -HelpText $reason
        [void][IO.Directory]::CreateDirectory($peer)
        $folderReason = 'Archive is now a folder "' + $peer + '". Restore the file or uncheck it in Queue.'
        Assert-GuiRestoreActionsBlocked -Handle $Handle -HelpText $folderReason
        [void](Save-FlitzZipScreenshot -Handle $Handle -Path $ScreenshotPath @CaptureSize)
        Invoke-GuiRestoreButton -Handle $Handle -Name 'Queue'
        [void](Wait-GuiPreviewElement -Handle $Handle -Name 'Add files' -Button)
        Invoke-ClientKey -Handle $Handle -VirtualKey 0x23
        Invoke-ClientKey -Handle $Handle -VirtualKey 0x20
        Invoke-GuiRestoreButton -Handle $Handle -Name 'Extract'
        [void](Wait-GuiPreviewElement -Handle $Handle -Name 'Start' -Button -Enabled $true)
        Write-Information 'Both restore actions identified the missing checked archive and its replacement folder. Unchecking it enabled the remaining input.' -InformationAction Continue
    } finally {
        if ([IO.Directory]::Exists($peer)) { [IO.Directory]::Delete($peer) }
        [IO.File]::Delete($offline)
        [IO.File]::Delete($peer)
    }
}

# Open Preview through its accessible button at the fitted window size. Check its public name and actual rendered row.
function Test-GuiRestorePreview {
    param([IntPtr]$Handle, [int]$ProcessId, [string]$Archive, [string]$Source, [string]$Destination,
          [string]$BasePath, [string]$Extension, [hashtable]$CaptureSize)
    Initialize-GuiRestoreClient
    $leaf = Split-Path -Leaf $Source
    $target = Join-Path $Destination $leaf
    $unrelated = Join-Path $Destination 'unrelated-restore-file.txt'
    if ((Test-Path -LiteralPath $target) -or (Test-Path -LiteralPath $unrelated)) { throw 'Restore smoke requires fresh fixture paths.' }
    $archiveHash = (Get-FileHash -LiteralPath $Archive).Hash
    $openButton = { param($OwnerHandle, $Name) Invoke-GuiRestoreButton -Handle $OwnerHandle -Name $Name }
    Invoke-NativePickerSelection -Handle $Handle -ProcessId $ProcessId -Selection $Archive -Cancel -OpenButton $openButton
    Invoke-NativePickerSelection -Handle $Handle -ProcessId $ProcessId -Selection (Split-Path -LiteralPath $Archive) -Folder -Cancel -OpenButton $openButton
    Write-Information 'Opened both Queue pickers through UI Automation and cancelled the owned shell dialogs.' -InformationAction Continue
    # Explorer supplied one file. End focuses its Queue row and Space unchecks it through ordinary keyboard input.
    Invoke-ClientKey -Handle $Handle -VirtualKey 0x23
    Invoke-ClientKey -Handle $Handle -VirtualKey 0x20
    Invoke-GuiRestoreButton -Handle $Handle -Name 'Extract'
    foreach ($name in @('Preview', 'Start')) {
        $disabled = Wait-GuiPreviewElement -Handle $Handle -Name $name -Button
        if ($disabled.Current.IsEnabled -or $disabled.Current.IsKeyboardFocusable -or $disabled.Current.BoundingRectangle.IsEmpty) {
            throw "Without a checked archive, '$name' must be visible and unavailable."
        }
    }
    Assert-GuiNameEncodingUnavailable -Handle $Handle
    Invoke-GuiRestoreButton -Handle $Handle -Name 'Destination'
    [void](Wait-GuiPreviewElement -Handle $Handle -Name ('Destination: ' + $Destination))
    Test-GuiOverwritePolicy -Handle $Handle
    Invoke-GuiRestoreButton -Handle $Handle -Name 'Queue'
    [void](Wait-GuiPreviewElement -Handle $Handle -Name 'Add files' -Button)
    Invoke-ClientKey -Handle $Handle -VirtualKey 0x23
    Invoke-ClientKey -Handle $Handle -VirtualKey 0x20
    Invoke-GuiRestoreButton -Handle $Handle -Name 'Extract'
    [void](Wait-GuiPreviewElement -Handle $Handle -Name ('Destination: ' + $Destination))
    Assert-GuiNameEncodingUnavailable -Handle $Handle
    Write-Information 'Configured the destination with no checked archive and retained it after reselecting the Explorer input.' -InformationAction Continue
    Test-GuiMissingRestoreInput -Handle $Handle -ProcessId $ProcessId -Archive $Archive -OpenButton $openButton `
        -ScreenshotPath "$BasePath-Blocked-Archive$Extension" -CaptureSize $CaptureSize
    $digests = @()
    $windowRect = New-Object FlitzZipNativeUi+RECT
    if (-not [FlitzZipNativeUi]::GetWindowRect($Handle, [ref]$windowRect)) { throw 'Cannot locate the preview window.' }
    try {
        foreach ($state in @('New', 'File exists')) {
            if ($state -ne 'New') { [IO.File]::WriteAllText($target, 'Keep these bytes.') }
            Invoke-GuiRestoreButton -Handle $Handle -Name 'Preview'
            $member = Wait-GuiPreviewElement -Handle $Handle -Member $leaf -DestinationState $state
            $route = [IO.Path]::GetFileName($Archive) + '  ' + [char]0x2192 + '  ' + $Destination
            if ($member.Current.Name.IndexOf($route, [StringComparison]::OrdinalIgnoreCase) -lt 0) {
                throw 'The preview must identify the exact archive and destination with a readable separator.'
            }
            $selection = $null
            if (-not $member.TryGetCurrentPattern([Windows.Automation.SelectionItemPattern]::Pattern, [ref]$selection)) {
                throw 'UI Automation did not expose selection on the preview member.'
            }
            if ($state -eq 'New') { $selection.Select() } else { Invoke-ClientKey -Handle $Handle -VirtualKey 0x23 }
            $selectDeadline = [DateTime]::UtcNow.AddSeconds(5)
            while (-not $selection.Current.IsSelected) {
                if ([DateTime]::UtcNow -ge $selectDeadline) { throw 'The preview member did not become selected.' }
                Start-Sleep -Milliseconds 50
            }
            $container = $selection.Current.SelectionContainer
            $selectionPattern = $null
            if (-not $container.TryGetCurrentPattern([Windows.Automation.SelectionPattern]::Pattern, [ref]$selectionPattern)) {
                throw 'UI Automation did not expose the preview list selection.'
            }
            $selected = @($selectionPattern.Current.GetSelection())
            if ($selected.Count -ne 1 -or -not $selected[0].Equals($member)) {
                throw 'UI Automation returned a different selected preview member.'
            }
            $bounds = $member.Current.BoundingRectangle
            if ($bounds.IsEmpty -or $bounds.Width -le 0 -or $bounds.Height -le 0) { throw 'Selected member has no visible bounds.' }
            $suffix = if ($state -eq 'New') { 'New' } else { 'Existing' }
            $path = "${BasePath}-Restore-Preview-$suffix$Extension"
            Save-FlitzZipScreenshot -Handle $Handle -Path $path @CaptureSize
            $digests += Get-GuiTextBodyDigest -Path $path -Dpi 96 -Offset @{ X = -$windowRect.Left; Y = -$windowRect.Top } `
                -Left ([int]$bounds.Left) -Top ([int]$bounds.Top) -Right ([int]$bounds.Right) -Bottom ([int]$bounds.Bottom)
            Invoke-ClientKey -Handle $Handle -VirtualKey 0x1B
            [void](Wait-GuiPreviewElement -Handle $Handle -Name 'Preview')
            if ($state -eq 'New' -and (Test-Path -LiteralPath $target)) { throw 'Preview created an output file.' }
        }
        if ($digests[0] -ceq $digests[1] -or [IO.File]::ReadAllText($target) -cne 'Keep these bytes.' -or
            (Get-FileHash -LiteralPath $Archive).Hash -cne $archiveHash) {
            throw 'The preview must display the changed member status and preserve caller bytes.'
        }
        [IO.File]::WriteAllText($unrelated, 'Keep unrelated bytes.')
        foreach ($choice in @('Cancel', 'Allow overwrite')) {
            Invoke-GuiRestoreButton -Handle $Handle -Name 'Start'
            [void](Wait-GuiPreviewElement -Handle $Handle -MatchingFile $target)
            if ($choice -eq 'Cancel') {
                Save-FlitzZipScreenshot -Handle $Handle -Path "${BasePath}-Confirm-Overwrite$Extension" @CaptureSize
            }
            if ([IO.File]::ReadAllText($target) -cne 'Keep these bytes.') { throw 'Extraction wrote before approval.' }
            Invoke-GuiRestoreButton -Handle $Handle -Name $choice
            if ($choice -eq 'Cancel') {
                [void](Wait-GuiPreviewElement -Handle $Handle -Name 'Start')
            }
        }
        $wanted = (Get-FileHash -LiteralPath $Source).Hash
        $deadline = [DateTime]::UtcNow.AddSeconds(15)
        while ((Get-FileHash -LiteralPath $target).Hash -cne $wanted) {
            if ([DateTime]::UtcNow -ge $deadline) { throw 'Approved extraction did not restore the original bytes.' }
            Start-Sleep -Milliseconds 80
        }
        if ([IO.File]::ReadAllText($unrelated) -cne 'Keep unrelated bytes.' -or (Get-FileHash -LiteralPath $Archive).Hash -cne $archiveHash) {
            throw 'The completed extraction changed unrelated data or its archive.'
        }
        Write-Information 'UI Automation selected the preview member and invoked Destination, Preview, Start, Cancel and Allow. Restored bytes match.' -InformationAction Continue
    } finally {
        foreach ($owned in @($target, $unrelated)) {
            if (Test-Path -LiteralPath $owned) { Remove-Item -LiteralPath $owned -Force }
        }
    }
}

Export-ModuleMember -Function Test-GuiRestorePreview, Assert-GuiRestoreActionsBlocked
