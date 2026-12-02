<#
    时间同步（电脑 → 开发板）
    -----------------------------------------------------------
    作用：一直读板子串口打印的状态行，一旦发现板子时间与电脑
          相差超过 2 秒（比如刚复位、刚烧录完），立刻把电脑当前
          时间发给板子，板子收到就改时间。
    用法：
        双击 时间同步.cmd          —— 常驻运行，按复位键也会自动对时
        powershell -File 时间同步.ps1 -Once   —— 只对时一次就退出
    说明：板子复位后没有电池保持时间，只能由电脑把时间送过去；
          关掉本脚本时板子仍可运行，只是时间停在编译时刻。
#>
param(
    [switch]$Once,          # 只同步一次就退出
    [string]$Port = ''      # 指定串口，留空则自动取第一个
)

$ErrorActionPreference = 'Continue'
$PianChaMiao = 2            # 偏差超过这个秒数才下发校时

function Get-ChaKou {
    $names = [System.IO.Ports.SerialPort]::GetPortNames()
    if ($names.Count -eq 0) { return $null }
    return $names[0]
}

if ([string]::IsNullOrWhiteSpace($Port)) { $Port = Get-ChaKou }
if ($null -eq $Port) {
    Write-Host '没有找到串口，请确认板子的 USB 已插好。' -ForegroundColor Red
    exit 1
}

Write-Host ''
Write-Host "时间同步已启动（串口 $Port，115200）" -ForegroundColor Cyan
if ($Once) {
    Write-Host '模式：只同步一次' -ForegroundColor DarkGray
} else {
    Write-Host '模式：常驻监听，板子复位后会自动对时；按 Ctrl+C 退出' -ForegroundColor DarkGray
}
Write-Host ''

$sp = New-Object System.IO.Ports.SerialPort($Port, 115200, 'None', 8, 'One')
$sp.NewLine = "`n"
$sp.ReadTimeout = 3000

try {
    $sp.Open()
} catch {
    Write-Host ("串口打开失败：$($_.Exception.Message)") -ForegroundColor Red
    Write-Host '可能被 CubeIDE 的串口终端或其他程序占用了，关掉后重试。' -ForegroundColor DarkYellow
    exit 1
}

$zhengZe = [regex]'(\d{4})-(\d{2})-(\d{2})\D+(\d{2}):(\d{2}):(\d{2})'
$yici = 0
$kaishi = Get-Date

try {
    $sp.DiscardInBuffer()          # 丢掉打开前的积压，保证读到的是刚打印的行
    while ($true) {
        # 积压太多说明读得慢，行已经过时，直接丢掉，按最新一行判断
        if ($sp.BytesToRead -gt 400) { $sp.DiscardInBuffer() }

        $line = $null
        try {
            $line = $sp.ReadLine()
        } catch {
            # 读超时，继续等
        }

        if ($line) {
            $m = $zhengZe.Match($line)
            if ($m.Success) {
                $banShiJian = New-Object DateTime(
                    [int]$m.Groups[1].Value, [int]$m.Groups[2].Value, [int]$m.Groups[3].Value,
                    [int]$m.Groups[4].Value, [int]$m.Groups[5].Value, [int]$m.Groups[6].Value)
                $dianNaoShiJian = Get-Date
                $cha = [math]::Abs(($dianNaoShiJian - $banShiJian).TotalSeconds)

                if ($cha -gt $PianChaMiao) {
                    $mingLing = 'T' + $dianNaoShiJian.ToString('yyyyMMddHHmmss') + "`r`n"
                    $sp.Write($mingLing)
                    Write-Host ("[{0}] 板子 {1}，与电脑差 {2:N1} 秒 → 已下发校时 {3}" -f `
                        (Get-Date).ToString('HH:mm:ss'), $banShiJian.ToString('yyyy-MM-dd HH:mm:ss'), $cha,
                        $dianNaoShiJian.ToString('yyyy-MM-dd HH:mm:ss')) -ForegroundColor Green
                    $yici++

                    # 等下一秒的状态行，确认板子确实改了时间
                    Start-Sleep -Milliseconds 1200
                    $sp.DiscardInBuffer()
                    $he = $null
                    try { $he = $sp.ReadLine() } catch { }
                    if ($he) {
                        $m2 = $zhengZe.Match($he)
                        if ($m2.Success) {
                            $xinShiJian = New-Object DateTime(
                                [int]$m2.Groups[1].Value, [int]$m2.Groups[2].Value, [int]$m2.Groups[3].Value,
                                [int]$m2.Groups[4].Value, [int]$m2.Groups[5].Value, [int]$m2.Groups[6].Value)
                            $cha2 = [math]::Abs(((Get-Date) - $xinShiJian).TotalSeconds)
                            if ($cha2 -le $PianChaMiao) {
                                Write-Host ("          校时成功，板子现在是 {0}" -f $xinShiJian.ToString('HH:mm:ss')) -ForegroundColor Green
                            } else {
                                Write-Host ("          校时后板子仍是 {0}，请检查串口连线" -f $xinShiJian.ToString('HH:mm:ss')) -ForegroundColor Yellow
                            }
                        }
                    }
                    if ($Once) { break }
                }
            }
        }

        if ($Once -and ((Get-Date) - $kaishi).TotalSeconds -gt 15) {
            Write-Host '15 秒内没有读到板子的时间信息，退出。' -ForegroundColor Yellow
            break
        }
    }
} finally {
    if ($sp.IsOpen) { $sp.Close() }
}

Write-Host ''
Write-Host ("本次共校时 $yici 次，脚本结束。") -ForegroundColor Cyan
