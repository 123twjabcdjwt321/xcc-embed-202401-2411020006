<#
    一键编译 + 烧录（CMSIS-DAP / OpenOCD）
    用法：在工程目录里右键“使用 PowerShell 运行”，或双击 烧录.cmd
    特点：每次运行都会先删掉 main.o 强制重新编译，
          固件里的初始时间取自编译时刻（__DATE__ / __TIME__），
          所以屏上的时间永远等于运行本脚本时的电脑时间。
#>

$ErrorActionPreference = 'Stop'
$proj = $PSScriptRoot
$out  = Join-Path $proj 'Debug'
$obj  = Join-Path $out 'obj'
$elf  = Join-Path $out '1103_UART_Mobile_Web.elf'

# ---------------- 1. 定位工具链（找不到就在 C:\ST 里搜索） ----------------
$gccBin = 'C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.14.3.rel1.win32_1.0.100.202602081740\tools\bin'
$ocdBin = 'C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.openocd.win32_2.4.500.202604080855\tools\bin'
$ocdScr = 'C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.debug.openocd_2.3.400.202606220929\resources\openocd\st_scripts'

if (-not (Test-Path (Join-Path $gccBin 'arm-none-eabi-gcc.exe'))) {
    $g = Get-ChildItem 'C:\ST' -Recurse -Filter 'arm-none-eabi-gcc.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($null -eq $g) { throw '找不到 arm-none-eabi-gcc.exe，请确认已安装 STM32CubeIDE' }
    $gccBin = $g.DirectoryName
}
if (-not (Test-Path (Join-Path $ocdBin 'openocd.exe'))) {
    $o = Get-ChildItem 'C:\ST' -Recurse -Filter 'openocd.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($null -eq $o) { throw '找不到 openocd.exe，请确认已安装 STM32CubeIDE' }
    $ocdBin = $o.DirectoryName
}
if (-not (Test-Path (Join-Path $ocdScr 'interface\cmsis-dap.cfg'))) {
    $s = Get-ChildItem 'C:\ST' -Recurse -Filter 'cmsis-dap.cfg' -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($null -eq $s) { throw '找不到 openocd 的 scripts 目录' }
    $ocdScr = $s.DirectoryName | Split-Path | Split-Path
}

$gcc    = Join-Path $gccBin 'arm-none-eabi-gcc.exe'
$size   = Join-Path $gccBin 'arm-none-eabi-size.exe'
$objcpy = Join-Path $gccBin 'arm-none-eabi-objcopy.exe'
$ocd    = Join-Path $ocdBin 'openocd.exe'

# ---------------- 2. 报告本次固件将使用的时间 ----------------
$now = Get-Date
Write-Host ''
Write-Host ('固件初始时间 = ' + $now.ToString('yyyy-MM-dd HH:mm:ss') + '  星期' + [int]$now.DayOfWeek) -ForegroundColor Cyan
Write-Host ''

# ---------------- 3. 编译 ----------------
New-Item -ItemType Directory -Force -Path $obj | Out-Null

$cflags = @(
    '-mcpu=cortex-m4','-mthumb','-mfpu=fpv4-sp-d16','-mfloat-abi=hard',
    '-DUSE_HAL_DRIVER','-DSTM32F407xx','-O0','-g3','-ffunction-sections','-fdata-sections','-Wall',
    "-I$proj\Core\Inc",
    "-I$proj\Drivers\STM32F4xx_HAL_Driver\Inc",
    "-I$proj\Drivers\STM32F4xx_HAL_Driver\Inc\Legacy",
    "-I$proj\Drivers\CMSIS\Device\ST\STM32F4xx\Include",
    "-I$proj\Drivers\CMSIS\Include"
)

$allSrc = @()
$allSrc += (Get-ChildItem (Join-Path $proj 'Core\Src') -Filter *.c | ForEach-Object { $_.FullName })
$allSrc += (Get-ChildItem (Join-Path $proj 'Drivers\STM32F4xx_HAL_Driver\Src') -Filter *.c | ForEach-Object { $_.FullName })

$needFull = $true
if (Test-Path $obj) {
    $cnt = (Get-ChildItem $obj -Filter *.o -ErrorAction SilentlyContinue).Count
    if ($cnt -ge ($allSrc.Count)) { $needFull = $false }   # 中间文件齐全，走增量
}

function Build-One([string]$src, [string]$dst) {
    $log = & $gcc @cflags -c $src -o $dst 2>&1
    if ($LASTEXITCODE -ne 0) {
        Write-Host ('编译失败：' + (Split-Path $src -Leaf)) -ForegroundColor Red
        $log | Out-String | Write-Host
        throw '编译中止'
    }
}

if ($needFull) {
    Write-Host '首次编译全部源码 ...' -ForegroundColor Yellow
    foreach ($s in $allSrc) {
        $o = Join-Path $obj ((Split-Path $s -Leaf) -replace '\.c$', '.o')
        Build-One $s $o
    }
    $st = Join-Path $obj 'startup.o'
    if (-not (Test-Path $st)) {
        & $gcc -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard `
              -c (Join-Path $proj 'Core\Startup\startup_stm32f407zetx.s') -o $st 2>&1 | Out-Null
    }
} else {
    # 增量编译：源文件比 .o 新就重编。
    # 注意：__DATE__ / __TIME__ 是在 shi_zhong.c 里展开的（SZ_SheZhiBianYiShiJian），
    # 所以 main.c 和 shi_zhong.c 每次都要重编，否则固件里的“编译时刻”还是上次的。
    $qiangZhi = @(
        (Join-Path $proj 'Core\Src\main.c'),
        (Join-Path $proj 'Core\Src\shi_zhong.c')
    )
    $rebuilt = 0
    foreach ($s in $allSrc) {
        $o = Join-Path $obj ((Split-Path $s -Leaf) -replace '\.c$', '.o')
        $need = (-not (Test-Path $o)) -or ((Get-Item $s).LastWriteTime -gt (Get-Item $o).LastWriteTime) -or ($qiangZhi -contains $s)
        if ($need) { Build-One $s $o; $rebuilt++ }
    }
    Write-Host ("增量编译完成，重编 " + $rebuilt + " 个文件（main.c / shi_zhong.c 已刷新编译时刻）。") -ForegroundColor Yellow
}

# ---------------- 4. 链接 + 生成 hex/bin ----------------
Write-Host '链接 ...' -ForegroundColor Yellow
$objs = (Get-ChildItem $obj -Filter *.o | ForEach-Object { $_.FullName })
$ld = @(
    '-mcpu=cortex-m4','-mthumb','-mfpu=fpv4-sp-d16','-mfloat-abi=hard',
    '-specs=nano.specs','-specs=nosys.specs','-Wl,--gc-sections',
    "-Wl,-Map=$out\1103_UART_Mobile_Web.map",
    '-T',"$proj\STM32F407ZETX_FLASH.ld",'-o',$elf
)
$log = & $gcc @ld @objs -lm 2>&1
if ($LASTEXITCODE -ne 0) { $log | Out-String | Write-Host; throw '链接失败' }
& $objcpy -O ihex $elf ($elf -replace '\.elf$', '.hex')
& $objcpy -O binary $elf ($elf -replace '\.elf$', '.bin')

& $size $elf | Write-Host

# ---------------- 5. 烧录 ----------------
Write-Host '烧录中 ...' -ForegroundColor Yellow
$elfTcl = $elf -replace '\\', '/'
$ocdArgs = @(
    '-s', $ocdScr,
    '-f', 'interface/cmsis-dap.cfg',
    '-c', 'cmsis-dap vid_pid 0xc251 0xf001',
    '-f', 'target/stm32f4x.cfg',
    '-c', "program {$elfTcl} verify reset exit"
)
$ocdLog = & $ocd @ocdArgs 2>&1
$okFlash = ($ocdLog | Out-String) -match 'Verified OK'
if (-not $okFlash) {
    $ocdLog | Out-String | Write-Host
    throw '烧录失败，请检查板子是否上电、CMSIS-DAP 是否插好'
}
Write-Host '烧录成功，已复位运行。' -ForegroundColor Green

# ---------------- 6. 串口回读 + 自动校时 ----------------
# 板子复位后没有电池保持时间，只能由电脑把当前时间送过去。
# 这里读到板子打印的状态行后，直接下发一次校时命令（T + 年月日时分秒）。
Start-Sleep -Milliseconds 1800
$ports = [System.IO.Ports.SerialPort]::GetPortNames()
if ($ports.Count -gt 0) {
    $portName = $ports[0]
    try {
        $sp = New-Object System.IO.Ports.SerialPort($portName, 115200, 'None', 8, 'One')
        $sp.NewLine = "`n"
        $sp.ReadTimeout = 1500
        $sp.Open()
        Start-Sleep -Milliseconds 200
        $sp.DiscardInBuffer()

        # 先等板子打出第一行，确认串口通了
        $first = $null
        try { $first = $sp.ReadLine() } catch { }
        if ($first -eq $null) {
            try { $first = $sp.ReadLine() } catch { }
        }

        # 下发校时命令（无条件，烧录这几十秒也可能跨秒）
        $cmdTime = Get-Date
        $cmd = 'T' + $cmdTime.ToString('yyyyMMddHHmmss') + "`r`n"
        $sp.Write($cmd)
        Write-Host ("已下发校时：{0}" -f $cmdTime.ToString('yyyy-MM-dd HH:mm:ss')) -ForegroundColor Green

        # 再读几行看结果
        Start-Sleep -Milliseconds 300
        $sp.DiscardInBuffer()
        $lines = @()
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 4) {
            try { $lines += $sp.ReadLine() } catch { }
        }
        $sp.Close()
        if ($lines.Count -gt 0) {
            Write-Host ''
            Write-Host ("串口 $portName 回读（校时后）：") -ForegroundColor Cyan
            $lines | Select-Object -First 3 | ForEach-Object { Write-Host ("  " + $_) }
        }
    } catch {
        Write-Host ("（串口 $portName 读取跳过：$($_.Exception.Message)）") -ForegroundColor DarkGray
    }
}
Write-Host ''
Write-Host '完成。' -ForegroundColor Green
