Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$HostScript = Join-Path $PSScriptRoot "host-server.ps1"
$ClientScript = Join-Path $PSScriptRoot "join-client.ps1"
$LogDir = Join-Path $ProjectRoot "Saved\Logs"
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null

$Form = New-Object System.Windows.Forms.Form
$Form.Text = "DarkAge (DA) Dedicated Server Monitor"
$Form.Size = New-Object System.Drawing.Size(860, 560)
$Form.StartPosition = "CenterScreen"
$Form.BackColor = [System.Drawing.Color]::FromArgb(24, 22, 20)
$Form.ForeColor = [System.Drawing.Color]::FromArgb(235, 225, 205)

$FontBold = New-Object System.Drawing.Font("Segoe UI", 10, [System.Drawing.FontStyle]::Bold)
$FontReg = New-Object System.Drawing.Font("Segoe UI", 9.5)
$FontMono = New-Object System.Drawing.Font("Consolas", 9)

# Status Header
$StatusLabel = New-Object System.Windows.Forms.Label
$StatusLabel.Location = New-Object System.Drawing.Point(16, 14)
$StatusLabel.Size = New-Object System.Drawing.Size(810, 26)
$StatusLabel.Font = $FontBold
$StatusLabel.Text = "Checking server status..."
$Form.Controls.Add($StatusLabel)

# Controls Row
$MapLabel = New-Object System.Windows.Forms.Label
$MapLabel.Location = New-Object System.Drawing.Point(16, 52)
$MapLabel.Size = New-Object System.Drawing.Size(40, 24)
$MapLabel.Font = $FontReg
$MapLabel.Text = "Map:"
$Form.Controls.Add($MapLabel)

$MapBox = New-Object System.Windows.Forms.ComboBox
$MapBox.Location = New-Object System.Drawing.Point(60, 48)
$MapBox.Size = New-Object System.Drawing.Size(170, 26)
$MapBox.DropDownStyle = "DropDownList"
[void]$MapBox.Items.Add("Lvl_SunderedReach")
[void]$MapBox.Items.Add("Lvl_Hollow")
$MapBox.SelectedIndex = 0
$Form.Controls.Add($MapBox)

$PortLabel = New-Object System.Windows.Forms.Label
$PortLabel.Location = New-Object System.Drawing.Point(242, 52)
$PortLabel.Size = New-Object System.Drawing.Size(40, 24)
$PortLabel.Font = $FontReg
$PortLabel.Text = "Port:"
$Form.Controls.Add($PortLabel)

$PortBox = New-Object System.Windows.Forms.TextBox
$PortBox.Location = New-Object System.Drawing.Point(285, 48)
$PortBox.Size = New-Object System.Drawing.Size(65, 24)
$PortBox.Text = "7777"
$Form.Controls.Add($PortBox)

function New-Btn($Text, $X, $W) {
    $B = New-Object System.Windows.Forms.Button
    $B.Text = $Text
    $B.Location = New-Object System.Drawing.Point($X, 46)
    $B.Size = New-Object System.Drawing.Size($W, 28)
    $B.FlatStyle = "Flat"
    $B.BackColor = [System.Drawing.Color]::FromArgb(52, 46, 38)
    $B.ForeColor = [System.Drawing.Color]::FromArgb(240, 228, 200)
    $Form.Controls.Add($B)
    return $B
}

$StartBtn = New-Btn "Start 24/7" 366 95
$StopBtn = New-Btn "Stop" 468 70
$JoinBtn = New-Btn "Join Local Client" 545 130
$LogsBtn = New-Btn "Open Logs" 682 100

$LogBox = New-Object System.Windows.Forms.TextBox
$LogBox.Location = New-Object System.Drawing.Point(16, 88)
$LogBox.Size = New-Object System.Drawing.Size(810, 415)
$LogBox.Multiline = $true
$LogBox.ScrollBars = "Vertical"
$LogBox.ReadOnly = $true
$LogBox.Font = $FontMono
$LogBox.BackColor = [System.Drawing.Color]::FromArgb(14, 13, 12)
$LogBox.ForeColor = [System.Drawing.Color]::FromArgb(210, 205, 190)
$Form.Controls.Add($LogBox)

$StartBtn.Add_Click({
    $Map = $MapBox.SelectedItem.ToString()
    $Port = $PortBox.Text.Trim()
    Start-Process powershell -ArgumentList "-NoExit", "-ExecutionPolicy", "Bypass", "-File", "`"$HostScript`"", "-Map", $Map, "-Port", $Port
})

$StopBtn.Add_Click({
    Get-CimInstance Win32_Process | Where-Object { $_.CommandLine -like "*host-server.ps1*" -or $_.Name -like "UnrealEditor-Cmd*" -or $_.Name -like "DAServer*" } | ForEach-Object {
        Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue
    }
})

$JoinBtn.Add_Click({
    $Port = $PortBox.Text.Trim()
    Start-Process powershell -ArgumentList "-ExecutionPolicy", "Bypass", "-File", "`"$ClientScript`"", "-Server", "127.0.0.1", "-Port", $Port
})

$LogsBtn.Add_Click({
    Start-Process explorer.exe $LogDir
})

$Timer = New-Object System.Windows.Forms.Timer
$Timer.Interval = 2000
$Timer.Add_Tick({
    $Port = 7777
    [void][int]::TryParse($PortBox.Text, [ref]$Port)
    $Proc = Get-Process -Name "UnrealEditor-Cmd*","DAServer*" -ErrorAction SilentlyContinue | Select-Object -First 1
    $Udp = Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue | Select-Object -First 1

    if ($Proc) {
        $RamMB = [math]::Round($Proc.WorkingSet64 / 1MB, 0)
        $Up = (Get-Date) - $Proc.StartTime
        $UdpText = if ($Udp) { "UDP $Port LISTENING" } else { "UDP $Port starting..." }
        $StatusLabel.ForeColor = [System.Drawing.Color]::FromArgb(120, 220, 120)
        $StatusLabel.Text = "ONLINE  |  PID $($Proc.Id)  |  $UdpText  |  RAM: ${RamMB} MB  |  Uptime: $($Up.ToString('hh\:mm\:ss'))"
    } else {
        $StatusLabel.ForeColor = [System.Drawing.Color]::FromArgb(235, 110, 95)
        $StatusLabel.Text = "OFFLINE  |  No DarkAge server process running"
    }

    $LatestLog = Get-ChildItem $LogDir -Filter "Server_*.log" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($LatestLog) {
        $Lines = Get-Content $LatestLog.FullName -Tail 120 -ErrorAction SilentlyContinue
        if ($Lines) {
            $LogBox.Text = ($Lines -join "`r`n")
            $LogBox.SelectionStart = $LogBox.Text.Length
            $LogBox.ScrollToCaret()
        }
    }
})
$Timer.Start()

[void]$Form.ShowDialog()
