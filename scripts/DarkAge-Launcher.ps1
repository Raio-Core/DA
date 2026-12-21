Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$ScriptDir = $PSScriptRoot
$InstallRoot = if (Test-Path (Join-Path $ScriptDir "..\DA.uproject")) {
    (Resolve-Path (Join-Path $ScriptDir "..")).Path
} else {
    if (Test-Path "D:\") { "D:\DarkAgeClient" } else { Join-Path $env:LOCALAPPDATA "DarkAgeClient" }
}
New-Item -ItemType Directory -Force -Path $InstallRoot | Out-Null

$ManifestUrl = "https://raiocore.raioix.com/downloads/darkage/version.json"
$LocalVersionFile = Join-Path $InstallRoot "local-version.json"

$Form = New-Object System.Windows.Forms.Form
$Form.Text = "DarkAge (DA) Playtest Launcher & Auto-Updater"
$Form.Size = New-Object System.Drawing.Size(640, 420)
$Form.StartPosition = "CenterScreen"
$Form.BackColor = [System.Drawing.Color]::FromArgb(22, 20, 18)
$Form.ForeColor = [System.Drawing.Color]::FromArgb(236, 226, 204)

$FontTitle = New-Object System.Drawing.Font("Segoe UI", 14, [System.Drawing.FontStyle]::Bold)
$FontBold = New-Object System.Drawing.Font("Segoe UI", 10, [System.Drawing.FontStyle]::Bold)
$FontReg = New-Object System.Drawing.Font("Segoe UI", 9.5)

$Title = New-Object System.Windows.Forms.Label
$Title.Location = New-Object System.Drawing.Point(20, 16)
$Title.Size = New-Object System.Drawing.Size(580, 30)
$Title.Font = $FontTitle
$Title.ForeColor = [System.Drawing.Color]::FromArgb(215, 175, 95)
$Title.Text = "DARKAGE (DA)  //  AUTO-UPDATING PLAYTEST LAUNCHER"
$Form.Controls.Add($Title)

$VersionLabel = New-Object System.Windows.Forms.Label
$VersionLabel.Location = New-Object System.Drawing.Point(20, 56)
$VersionLabel.Size = New-Object System.Drawing.Size(580, 44)
$VersionLabel.Font = $FontReg
$VersionLabel.Text = "Checking for updates..."
$Form.Controls.Add($VersionLabel)

$ServerLabel = New-Object System.Windows.Forms.Label
$ServerLabel.Location = New-Object System.Drawing.Point(20, 114)
$ServerLabel.Size = New-Object System.Drawing.Size(140, 24)
$ServerLabel.Font = $FontBold
$ServerLabel.Text = "Select Server:"
$Form.Controls.Add($ServerLabel)

$ServerBox = New-Object System.Windows.Forms.ComboBox
$ServerBox.Location = New-Object System.Drawing.Point(20, 142)
$ServerBox.Size = New-Object System.Drawing.Size(580, 28)
$ServerBox.Font = $FontReg
[void]$ServerBox.Items.Add("127.0.0.1:7777  (Localhost PC / Mac)")
[void]$ServerBox.Items.Add("192.168.1.103:7777  (LAN PC Host - Sundered Reach)")
[void]$ServerBox.Items.Add("192.168.1.143:7777  (LAN Mac Host - Sundered Reach)")
$ServerBox.SelectedIndex = 0
$Form.Controls.Add($ServerBox)

$NotesBox = New-Object System.Windows.Forms.TextBox
$NotesBox.Location = New-Object System.Drawing.Point(20, 184)
$NotesBox.Size = New-Object System.Drawing.Size(580, 120)
$NotesBox.Multiline = $true
$NotesBox.ReadOnly = $true
$NotesBox.ScrollBars = "Vertical"
$NotesBox.BackColor = [System.Drawing.Color]::FromArgb(14, 13, 12)
$NotesBox.ForeColor = [System.Drawing.Color]::FromArgb(205, 198, 182)
$NotesBox.Font = $FontReg
$NotesBox.Text = "Connecting to RaioCore update feed..."
$Form.Controls.Add($NotesBox)

function New-LauncherBtn($Text, $X, $W) {
    $B = New-Object System.Windows.Forms.Button
    $B.Text = $Text
    $B.Location = New-Object System.Drawing.Point($X, 322)
    $B.Size = New-Object System.Drawing.Size($W, 38)
    $B.FlatStyle = "Flat"
    $B.Font = $FontBold
    $B.BackColor = [System.Drawing.Color]::FromArgb(62, 52, 38)
    $B.ForeColor = [System.Drawing.Color]::FromArgb(245, 232, 200)
    $Form.Controls.Add($B)
    return $B
}

$CheckBtn = New-LauncherBtn "Check Updates" 20 140
$UpdateBtn = New-LauncherBtn "Close Client & Update" 172 200
$PlayBtn = New-LauncherBtn "Play DarkAge" 384 216
$UpdateBtn.Enabled = $false

$script:RemoteManifest = $null

function Get-RunningClients {
    return Get-Process -Name "DA","DarkAge*","UnrealEditor" -ErrorAction SilentlyContinue
}

function Get-LocalCommit {
    if (Test-Path $LocalVersionFile) {
        try { return (Get-Content $LocalVersionFile -Raw | ConvertFrom-Json).commit } catch {}
    }
    if (Test-Path (Join-Path $InstallRoot ".git")) {
        return (git -C $InstallRoot rev-parse --short HEAD 2>$null)
    }
    return "none"
}

function Check-ForUpdates {
    $Local = Get-LocalCommit
    try {
        $Manifest = Invoke-RestMethod -Uri $ManifestUrl -TimeoutSec 5
        $script:RemoteManifest = $Manifest
        $Remote = $Manifest.commit
        $NotesBox.Text = "Latest Release: $($Manifest.version) ($Remote)`r`n$($Manifest.notes)"
        if ($Local -ne $Remote) {
            $VersionLabel.ForeColor = [System.Drawing.Color]::FromArgb(240, 195, 85)
            $VersionLabel.Text = "Update available! Installed: $Local  ->  Latest: $Remote`r`nClick 'Close Client & Update' to sync cleanly."
            $UpdateBtn.Enabled = $true
        } else {
            $VersionLabel.ForeColor = [System.Drawing.Color]::FromArgb(130, 220, 130)
            $VersionLabel.Text = "Up to date ($Local). Ready to play!"
            $UpdateBtn.Enabled = $false
        }
    } catch {
        $VersionLabel.ForeColor = [System.Drawing.Color]::FromArgb(200, 185, 160)
        $VersionLabel.Text = "Local version: $Local (update feed offline or unreachable)"
    }
}

$CheckBtn.Add_Click({ Check-ForUpdates })

$UpdateBtn.Add_Click({
    $Running = Get-RunningClients
    if ($Running) {
        $Ans = [System.Windows.Forms.MessageBox]::Show(
            "DarkAge client is currently open and locks game files while running.`nClose the running client now and apply the update?",
            "Close Client to Update",
            [System.Windows.Forms.MessageBoxButtons]::YesNo,
            [System.Windows.Forms.MessageBoxIcon]::Question)
        if ($Ans -ne [System.Windows.Forms.DialogResult]::Yes) { return }
        $Running | Stop-Process -Force -ErrorAction SilentlyContinue
        Start-Sleep -Seconds 2
    }

    if (Test-Path (Join-Path $InstallRoot ".git")) {
        $NotesBox.Text = "Pulling latest DarkAge updates via Git..."
        git -C $InstallRoot pull origin master 2>&1 | Out-Null
    } elseif ($script:RemoteManifest -and $script:RemoteManifest.packageUrl) {
        $ZipPath = Join-Path $env:TEMP "DarkAge-Win64.zip"
        $NotesBox.Text = "Downloading $($script:RemoteManifest.packageUrl)..."
        Invoke-WebRequest -Uri $script:RemoteManifest.packageUrl -OutFile $ZipPath
        Expand-Archive -Path $ZipPath -DestinationPath $InstallRoot -Force
    }

    if ($script:RemoteManifest) {
        $script:RemoteManifest | ConvertTo-Json | Set-Content -Path $LocalVersionFile -Encoding UTF8
    }
    Check-ForUpdates
})

$PlayBtn.Add_Click({
    $Selected = $ServerBox.Text.Split(" ")[0].Trim()
    if (-not $Selected) { $Selected = "127.0.0.1:7777" }
    $Parts = $Selected.Split(":")
    $HostIP = $Parts[0]
    $Port = if ($Parts.Count -gt 1) { [int]$Parts[1] } else { 7777 }

    $PackagedExe = Join-Path $InstallRoot "DA.exe"
    $JoinScript = Join-Path $InstallRoot "scripts\join-client.ps1"
    if (Test-Path $PackagedExe) {
        Start-Process -FilePath $PackagedExe -ArgumentList "${HostIP}:${Port}", "-windowed", "-ResX=1280", "-ResY=720"
    } elseif (Test-Path $JoinScript) {
        Start-Process powershell -ArgumentList "-ExecutionPolicy", "Bypass", "-File", "`"$JoinScript`"", "-Server", $HostIP, "-Port", $Port
    } else {
        [System.Windows.Forms.MessageBox]::Show("Click 'Close Client & Update' first to download the DarkAge client.", "DarkAge Launcher")
    }
})

$Timer = New-Object System.Windows.Forms.Timer
$Timer.Interval = 60000
$Timer.Add_Tick({ Check-ForUpdates })
$Timer.Start()

Check-ForUpdates
[void]$Form.ShowDialog()
