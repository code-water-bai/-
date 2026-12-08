# ============================================================
# 一键编译脚本
# 同时生成：
#   build\property_system.exe  控制台版本
#   build\property_gui.exe     可视化 Web 界面版本
# 优先使用 g++；找不到时自动定位 Visual Studio 的 MSVC。
# ============================================================

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$src = Join-Path $root 'src'
$buildDir = Join-Path $root 'build'
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

# 两个程序共用的 C++ 业务模块。
$common = @(
    (Join-Path $src 'input_utils.cpp'),
    (Join-Path $src 'data_store.cpp'),
    (Join-Path $src 'auth_manager.cpp'),
    (Join-Path $src 'resident_manager.cpp'),
    (Join-Path $src 'service_manager.cpp'),
    (Join-Path $src 'fee_manager.cpp'),
    (Join-Path $src 'report_manager.cpp')
)

# 控制台菜单版本。
$consoleSources = $common + @(
    (Join-Path $src 'menu_system.cpp'),
    (Join-Path $src 'main.cpp')
)

# 可视化 Web 界面版本。
$guiSources = $common + @(
    (Join-Path $src 'web_server.cpp'),
    (Join-Path $src 'web_main.cpp')
)

$consoleOutput = Join-Path $buildDir 'property_system.exe'
$guiOutput = Join-Path $buildDir 'property_gui.exe'

$gpp = Get-Command g++ -ErrorAction SilentlyContinue
if ($null -ne $gpp) {
    & $gpp.Source -std=c++17 -O2 -Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8 @consoleSources -o $consoleOutput
    if ($LASTEXITCODE -ne 0) { throw "控制台版本编译失败，退出码：$LASTEXITCODE" }

    & $gpp.Source -std=c++17 -O2 -Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8 @guiSources -o $guiOutput -lws2_32 -lshell32
    if ($LASTEXITCODE -ne 0) { throw "可视化版本编译失败，退出码：$LASTEXITCODE" }

    Write-Host "编译成功：$consoleOutput"
    Write-Host "编译成功：$guiOutput"
    exit 0
}

# 查找 Visual Studio Installer 提供的 vswhere.exe。
$vswhereCandidates = @(
    (Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'),
    (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\Installer\vswhere.exe')
)
$vswhere = $vswhereCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if ($null -eq $vswhere) {
    throw '未找到 g++，也未找到 Visual Studio 的 vswhere.exe。请安装 C++ 编译器。'
}

$vsPath = (& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath).Trim()
if ([string]::IsNullOrWhiteSpace($vsPath)) {
    throw '未找到安装了 C++ 生成工具的 Visual Studio。'
}

$vsDevCmd = Join-Path $vsPath 'Common7\Tools\VsDevCmd.bat'
if (-not (Test-Path -LiteralPath $vsDevCmd)) {
    throw "未找到 Visual Studio 开发环境脚本：$vsDevCmd"
}

# 读取 VsDevCmd 设置好的环境变量，并导入当前 PowerShell 进程。
$environmentText = & cmd.exe /d /c "`"$vsDevCmd`" -arch=x64 -host_arch=x64 >nul && set"
foreach ($line in $environmentText) {
    $separator = $line.IndexOf('=')
    if ($separator -gt 0) {
        [Environment]::SetEnvironmentVariable($line.Substring(0, $separator), $line.Substring($separator + 1), 'Process')
    }
}

$cl = Get-Command cl.exe -ErrorAction SilentlyContinue
if ($null -eq $cl) {
    throw 'Visual Studio 环境已加载，但仍找不到 cl.exe。'
}

$commonArgs = @('/nologo', '/std:c++17', '/EHsc', '/utf-8', '/W4', "/Fo$buildDir\")
& $cl.Source @commonArgs "/Fe$consoleOutput" @consoleSources
if ($LASTEXITCODE -ne 0) { throw "控制台版本编译失败，退出码：$LASTEXITCODE" }

& $cl.Source @commonArgs "/Fe$guiOutput" @guiSources ws2_32.lib shell32.lib
if ($LASTEXITCODE -ne 0) { throw "可视化版本编译失败，退出码：$LASTEXITCODE" }

Write-Host "编译成功：$consoleOutput"
Write-Host "编译成功：$guiOutput"