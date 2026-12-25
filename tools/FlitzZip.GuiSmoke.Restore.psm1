# Public Windows accessibility and byte comparisons for the packaged restore scenario.
$ErrorActionPreference = 'Stop'

# Include the independent MSAA tree when diagnosing a native UI Automation failure.
function Initialize-GuiRestoreClient {
    Add-Type -AssemblyName UIAutomationClient
    Add-Type -AssemblyName UIAutomationTypes
    Add-Type -AssemblyName Accessibility
    if ('FlitzZip.Smoke.RestoreClient' -as [type]) {
        [FlitzZip.Smoke.RestoreClient]::ValidateContract([Accessibility.IAccessible])
        return
    }
    # The desktop COM wrapper is loaded by the current runtime. Do not mix
    # its implementation assembly with Add-Type's newer System.Runtime refs.
    Add-Type -Namespace FlitzZip.Smoke -Name RestoreClient -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("oleacc.dll")]
[System.Runtime.InteropServices.DefaultDllImportSearchPaths(System.Runtime.InteropServices.DllImportSearchPath.System32)]
private static extern int AccessibleObjectFromWindow(System.IntPtr window, uint id, ref System.Guid iid,
    out System.IntPtr result);

// Resolve exactly the five original accessors on the actual loaded managed
// COM interface. No alternate interface, raw vtable or dynamic name binding.
private sealed class InterfaceContract {
    public readonly System.Type Type;
    public readonly System.Reflection.MethodInfo Name, ChildCount, State, Role, Value;

    public InterfaceContract(System.Type type) {
        if (type == null || !type.IsInterface || !type.IsImport ||
            type.FullName != "Accessibility.IAccessible" ||
            type.Assembly.GetName().Name != "Accessibility" ||
            type.GUID != new System.Guid("618736E0-3C3D-11CF-810C-00AA00389B71"))
            throw new System.InvalidOperationException("The loaded MSAA interface does not match IAccessible.");
        Type = type;
        Name = Getter(type, "get_accName", typeof(string), typeof(object));
        ChildCount = Getter(type, "get_accChildCount", typeof(int));
        State = Getter(type, "get_accState", typeof(object), typeof(object));
        Role = Getter(type, "get_accRole", typeof(object), typeof(object));
        Value = Getter(type, "get_accValue", typeof(string), typeof(object));
    }

    private static System.Reflection.MethodInfo Getter(System.Type type, string name, System.Type result,
        params System.Type[] arguments) {
        var getter = type.GetMethod(name, arguments);
        if (getter == null || !getter.IsPublic || getter.IsStatic ||
            getter.DeclaringType != type || getter.ReturnType != result)
            throw new System.InvalidOperationException("Unexpected MSAA getter contract: " + name);
        var parameters = getter.GetParameters();
        if (parameters.Length != arguments.Length)
            throw new System.InvalidOperationException("Unexpected MSAA getter parameter count: " + name);
        for (int i = 0; i < parameters.Length; ++i)
            if (parameters[i].ParameterType != arguments[i])
                throw new System.InvalidOperationException("Unexpected MSAA getter parameter: " + name);
        return getter;
    }
}

public static void ValidateContract(System.Type type) {
    new InterfaceContract(type);
}

private static object Open(System.IntPtr window, InterfaceContract contract) {
    var iid = contract.Type.GUID;
    System.IntPtr result;
    int hr = AccessibleObjectFromWindow(window, 0xFFFFFFFCu, ref iid, out result);
    System.Runtime.InteropServices.Marshal.ThrowExceptionForHR(hr);
    if (hr != 0 || result == System.IntPtr.Zero)
        throw new System.InvalidOperationException("MSAA did not return the requested IAccessible interface.");

    try {
        // The successful native call gives this code one interface reference.
        // Release that raw reference exactly once, even if wrapper acquisition
        // or its contract check fails. The managed RCW may be shared; let the
        // runtime govern its reference rather than invalidating another owner.
        var client = System.Runtime.InteropServices.Marshal.GetObjectForIUnknown(result);
        if (!System.Runtime.InteropServices.Marshal.IsComObject(client) || !contract.Type.IsInstanceOfType(client))
            throw new System.InvalidOperationException("MSAA did not expose the loaded IAccessible interface.");
        return client;
    } finally { System.Runtime.InteropServices.Marshal.Release(result); }
}

private static object ReadGetter(System.Reflection.MethodInfo getter, object client, params object[] arguments) {
    try { return getter.Invoke(client, arguments); }
    catch (System.Reflection.TargetInvocationException error) {
        if (error.InnerException == null) throw;
        System.Runtime.ExceptionServices.ExceptionDispatchInfo.Capture(error.InnerException).Throw();
        throw;
    }
}

private static int CheckedChildCount(int count) {
    // The smoke fixture is small. A broken or hostile provider must not
    // expand this diagnostic traversal without an independently admitted bound.
    if (count < 0 || count > 4096)
        throw new System.InvalidOperationException("MSAA child count is outside the smoke diagnostic bound.");
    return count;
}

public static string Describe(System.IntPtr window, System.Type type) {
    var contract = new InterfaceContract(type);
    var client = Open(window, contract);
    try {
        var summary = new System.Text.StringBuilder((string)ReadGetter(contract.Name, client, 0));
        int count = CheckedChildCount((int)ReadGetter(contract.ChildCount, client));
        summary.AppendFormat(" ({0} children)", count);
        for (int id = 1; id <= System.Math.Min(count, 5); ++id)
            summary.Append(" | ").Append((string)ReadGetter(contract.Name, client, id));
        return summary.ToString();
    } finally { System.GC.KeepAlive(client); }
}

public static void RequireCombo(System.IntPtr window, System.Type type, string name, string value,
    bool enabled, bool expanded) {
    const int ComboBox = 0x2e, Unavailable = 0x1, Expanded = 0x200, Collapsed = 0x400;
    var contract = new InterfaceContract(type);
    var client = Open(window, contract);
    try {
        int count = CheckedChildCount((int)ReadGetter(contract.ChildCount, client));
        for (int id = 1; id <= count; ++id) {
            if (!System.String.Equals((string)ReadGetter(contract.Name, client, id), name,
                System.StringComparison.Ordinal)) continue;
            int state = System.Convert.ToInt32(ReadGetter(contract.State, client, id));
            int expected = (enabled ? 0 : Unavailable) | (expanded ? Expanded : Collapsed);
            if (System.Convert.ToInt32(ReadGetter(contract.Role, client, id)) == ComboBox &&
                (state & (Unavailable | Expanded | Collapsed)) == expected &&
                System.String.Equals((string)ReadGetter(contract.Value, client, id), value,
                    System.StringComparison.Ordinal)) return;
            throw new System.InvalidOperationException("MSAA reported the wrong role, state or value for '" + name + "'.");
        }
        throw new System.InvalidOperationException("MSAA did not expose '" + name + "'.");
    } finally { System.GC.KeepAlive(client); }
}

'@
    [FlitzZip.Smoke.RestoreClient]::ValidateContract([Accessibility.IAccessible])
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
    $native = [FlitzZip.Smoke.RestoreClient]::Describe($Handle, [Accessibility.IAccessible])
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
    $field = Wait-GuiPreviewElement -Handle $Handle -Name 'Member name encoding' -Enabled $false
    if ($field.Current.ControlType -ne [Windows.Automation.ControlType]::ComboBox -or
        $field.Current.IsKeyboardFocusable -or $field.Current.HasKeyboardFocus -or $field.Current.BoundingRectangle.IsEmpty) {
        throw 'Member name encoding must be a visible unavailable combo box for this selection.'
    }
    $expand = $field.GetCurrentPattern([Windows.Automation.ExpandCollapsePattern]::Pattern)
    if ($expand.Current.ExpandCollapseState -ne [Windows.Automation.ExpandCollapseState]::Collapsed) {
        throw 'The unavailable encoding field still exposes an open chooser.'
    }
    [FlitzZip.Smoke.RestoreClient]::RequireCombo($Handle, [Accessibility.IAccessible], 'Member name encoding', 'Format default', $false, $false)
}

# Purpose: Exercise the packaged combo and compare UI Automation selection with the MSAA value.
# Inputs: Window, field label, initial value and selection order. Outputs: The exercised UI Automation field.
function Test-GuiRestoreCombo {
    param([IntPtr]$Handle, [string]$Label, [string]$Initial, [string[]]$Choices)
    $field = Wait-GuiPreviewElement -Handle $Handle -Name $Label -Enabled $true
    if ($field.Current.ControlType -ne [Windows.Automation.ControlType]::ComboBox -or
        -not $field.Current.IsKeyboardFocusable -or $field.Current.BoundingRectangle.IsEmpty) {
        throw "'$Label' must be a visible, focusable Windows combo box."
    }
    $expand = $field.GetCurrentPattern([Windows.Automation.ExpandCollapsePattern]::Pattern)
    $selection = $field.GetCurrentPattern([Windows.Automation.SelectionPattern]::Pattern)
    $selected = @($selection.Current.GetSelection())
    if ($selected.Count -ne 1 -or $selected[0].Current.Name -cne $Initial) {
        throw "The packaged profile did not start with '$Initial' for '$Label'."
    }
    [FlitzZip.Smoke.RestoreClient]::RequireCombo($Handle, [Accessibility.IAccessible], $Label, $Initial, $true, $false)
    foreach ($name in $Choices) {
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
        [FlitzZip.Smoke.RestoreClient]::RequireCombo($Handle, [Accessibility.IAccessible], $Label, $name, $true, $false)
    }
    return $field
}

# Require both controls to expose the same live reason through the separate Windows automation client.
function Assert-GuiRestoreActionsBlocked {
    param([IntPtr]$Handle, [string]$HelpText)
    Initialize-GuiRestoreClient
    foreach ($name in @('Preview', 'Start')) {
        [void](Wait-GuiPreviewElement -Handle $Handle -Name $name -Button -Enabled $false -HelpText $HelpText)
    }
}

# Purpose: Close the encoding chooser when the Queue's checked TAR becomes a ZIP at the same path.
# Inputs: Extract window and the two owned fixture paths. Outputs: Requires enabled choices and disabled replacement.
function Test-GuiNameEncodingReplacement {
    param([IntPtr]$Handle, [string]$Peer, [string]$Replacement)
    $choices = @('Windows ANSI', 'UTF-8', 'Format default')
    $field = Test-GuiRestoreCombo -Handle $Handle -Label 'Member name encoding' -Initial 'Format default' -Choices $choices
    $expand = $field.GetCurrentPattern([Windows.Automation.ExpandCollapsePattern]::Pattern)
    $expand.Expand()
    $deadline = [DateTime]::UtcNow.AddSeconds(5)
    while ($expand.Current.ExpandCollapseState -ne [Windows.Automation.ExpandCollapseState]::Expanded) {
        if ([DateTime]::UtcNow -ge $deadline) { throw 'The encoding chooser did not reopen.' }
        Start-Sleep -Milliseconds 50
    }
    [FlitzZip.Smoke.RestoreClient]::RequireCombo($Handle, [Accessibility.IAccessible], 'Member name encoding', 'Format default', $true, $true)
    [IO.File]::Replace($Replacement, $Peer, [NullString]::Value)
    [void](Wait-GuiPreviewElement -Handle $Handle -Name 'Member name encoding' -Enabled $false)
    [void](Wait-GuiPreviewElement -Handle $Handle -Name 'Start' -Button -Enabled $true)
    Assert-GuiNameEncodingUnavailable -Handle $Handle
    Write-Information 'UI Automation selected all three encoding values. UI Automation and MSAA confirmed that ZIP replacement closed and disabled the chooser.' -InformationAction Continue
}

# Lose a second checked archive accepted through the file picker. An explicit uncheck admits the first.
function Test-GuiMissingRestoreInput {
    param([IntPtr]$Handle, [int]$ProcessId, [string]$Source, [string]$FixtureCli, [scriptblock]$OpenButton,
          [string]$ScreenshotPath, [hashtable]$CaptureSize)
    $peer = Join-Path ([IO.Path]::GetDirectoryName($Source)) ('restore-peer-' + [Guid]::NewGuid().ToString('N') + '.zip')
    $offline = $peer + '.offline'
    $replacement = $peer + '.replacement.zip'
    try {
        & $FixtureCli compress --format tar --output $peer $Source | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "Creating the renamed TAR fixture failed with exit code $LASTEXITCODE." }
        & $FixtureCli compress --format zip --output $replacement $Source | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "Creating the ZIP replacement failed with exit code $LASTEXITCODE." }
        Invoke-GuiRestoreButton -Handle $Handle -Name 'Queue'
        Invoke-NativePickerSelection -Handle $Handle -ProcessId $ProcessId -Selection $peer -OpenButton $OpenButton
        Invoke-GuiRestoreButton -Handle $Handle -Name 'Extract'
        [void](Wait-GuiPreviewElement -Handle $Handle -Name 'Start' -Button -Enabled $true)
        Test-GuiNameEncodingReplacement -Handle $Handle -Peer $peer -Replacement $replacement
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
        [IO.File]::Delete($replacement)
        [IO.File]::Delete($offline)
        [IO.File]::Delete($peer)
    }
}

# Open Preview through its accessible button at the fitted window size. Check its public name and actual rendered row.
function Test-GuiRestorePreview {
    param([IntPtr]$Handle, [int]$ProcessId, [string]$Archive, [string]$Source, [string]$FixtureCli, [string]$Destination,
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
    [void](Test-GuiRestoreCombo -Handle $Handle -Label 'Overwrite policy' -Initial 'Ask before overwriting' `
        -Choices @('Overwrite without asking', 'Ask before overwriting'))
    Write-Information 'UI Automation selected both overwrite policies on the packaged Extract page.' -InformationAction Continue
    Invoke-GuiRestoreButton -Handle $Handle -Name 'Queue'
    [void](Wait-GuiPreviewElement -Handle $Handle -Name 'Add files' -Button)
    Invoke-ClientKey -Handle $Handle -VirtualKey 0x23
    Invoke-ClientKey -Handle $Handle -VirtualKey 0x20
    Invoke-GuiRestoreButton -Handle $Handle -Name 'Extract'
    [void](Wait-GuiPreviewElement -Handle $Handle -Name ('Destination: ' + $Destination))
    Assert-GuiNameEncodingUnavailable -Handle $Handle
    Write-Information 'Configured the destination with no checked archive and retained it after reselecting the Explorer input.' -InformationAction Continue
    Test-GuiMissingRestoreInput -Handle $Handle -ProcessId $ProcessId -Source $Source -FixtureCli $FixtureCli -OpenButton $openButton `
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
