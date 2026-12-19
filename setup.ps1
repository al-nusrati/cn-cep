# setup.ps1 - prepares a fresh Windows computer for cn-cep after "git clone":
#   1. C++ tools (MSYS2 UCRT64: g++, CMake, Ninja)
#   2. Java 21 (JDK)
#   3. Maven
#   4. Python packages from requirements.txt (only needed for sim/)
#   5. builds the engine and runs the 14 tests
#   6. downloads the app's libraries (JavaFX, Gson) and compiles the app
#   7. firewall rule for peer.exe (only when run as administrator)
#
# Run it from the repo folder:
#   powershell -ExecutionPolicy Bypass -File .\setup.ps1
# Only check and build, never install anything:
#   powershell -ExecutionPolicy Bypass -File .\setup.ps1 -NoInstall

param(
    [switch]$NoInstall,
    [string]$Msys = 'C:\msys64'
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # Invoke-WebRequest is very slow with the progress bar
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$Root = $PSScriptRoot
$Ucrt = Join-Path $Msys 'ucrt64\bin'
$MavenVersion = '3.9.9'
$MavenHome = Join-Path $env:LOCALAPPDATA "cn-cep\apache-maven-$MavenVersion"

function Step($text) { Write-Host "`n== $text" -ForegroundColor Cyan }
function Ok($text) { Write-Host "   ok: $text" -ForegroundColor Green }
function Warn($text) { Write-Host "   warning: $text" -ForegroundColor Yellow }
function Fail($text) { Write-Host "   FAILED: $text" -ForegroundColor Red; exit 1 }
function Have($cmd) { [bool](Get-Command $cmd -ErrorAction SilentlyContinue) }

# read PATH again from the registry, so programs installed a moment ago are found
function Reload-Path {
    $env:Path = [Environment]::GetEnvironmentVariable('Path', 'Machine') + ';' +
                [Environment]::GetEnvironmentVariable('Path', 'User')
}

# add a folder to the user's PATH (for new terminals) and to this session
function Add-UserPath($dir) {
    $user = [Environment]::GetEnvironmentVariable('Path', 'User')
    if (-not $user) { $user = '' }
    if (($user -split ';') -notcontains $dir) {
        [Environment]::SetEnvironmentVariable('Path', ($user.TrimEnd(';') + ';' + $dir).TrimStart(';'), 'User')
    }
    if (($env:Path -split ';') -notcontains $dir) { $env:Path = "$dir;$env:Path" }
}

function Winget-Install($id) {
    if ($NoInstall) { Fail "$id is missing (run without -NoInstall to install it)" }
    if (-not (Have winget)) { Fail "winget not found. Install 'App Installer' from the Microsoft Store, or install $id by hand" }
    Write-Host "   installing $id with winget ..."
    winget install --id $id -e --accept-source-agreements --accept-package-agreements
    if ($LASTEXITCODE -ne 0) { Fail "winget could not install $id" }
    Reload-Path
}

# run a program with all output hidden and return its exit code
# (Windows PowerShell 5.1 turns redirected stderr into errors, which would stop the script)
function Quiet($exe, [string[]]$argList) {
    $old = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try { & $exe @argList *> $null } catch { }
    $code = $LASTEXITCODE
    $ErrorActionPreference = $old
    return $code
}

# major Java version on PATH (21 for "21.0.5"), 0 if there is none
function Java-Major {
    if (-not (Have java)) { return 0 }
    $line = (cmd /c "java -version 2>&1") | Select-Object -First 1
    if ($line -match '"(\d+)') { return [int]$Matches[1] }
    return 0
}

# ------------------------------------------------------------------ 1. C++ tools
Step 'C++ tools: g++, CMake, Ninja (MSYS2 UCRT64)'
if ((Have g++) -and (Have cmake) -and (Have ninja)) {
    Ok 'already on PATH'
} else {
    if (-not (Test-Path (Join-Path $Msys 'usr\bin\bash.exe'))) { Winget-Install 'MSYS2.MSYS2' }
    $bash = Join-Path $Msys 'usr\bin\bash.exe'
    if (-not (Test-Path $bash)) { Fail "MSYS2 not found at $Msys (use -Msys <folder> if it is somewhere else)" }
    if ($NoInstall) { Fail 'g++, cmake or ninja is missing' }
    Write-Host '   installing g++, cmake and ninja with pacman ...'
    & $bash -lc 'pacman -S --needed --noconfirm mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja'
    if ($LASTEXITCODE -ne 0) { Fail 'pacman could not install the packages' }
    Add-UserPath $Ucrt
    foreach ($t in 'g++', 'cmake', 'ninja') { if (-not (Have $t)) { Fail "$t not found in $Ucrt" } }
}
Ok ((& g++ --version) | Select-Object -First 1)
Ok ((& cmake --version) | Select-Object -First 1)

# ------------------------------------------------------------------ 2. Java 21
Step 'Java 21 (JDK)'
if ((Java-Major) -lt 21 -or -not (Have javac)) {
    Winget-Install 'EclipseAdoptium.Temurin.21.JDK'
    # an older Java may still come first on PATH: put the new JDK in front
    $jdk = Get-ChildItem 'C:\Program Files\Eclipse Adoptium' -Directory -Filter 'jdk-21*' -ErrorAction SilentlyContinue |
           Sort-Object Name -Descending | Select-Object -First 1
    if ($jdk) {
        [Environment]::SetEnvironmentVariable('JAVA_HOME', $jdk.FullName, 'User')
        $env:JAVA_HOME = $jdk.FullName
        Add-UserPath (Join-Path $jdk.FullName 'bin')
        $env:Path = (Join-Path $jdk.FullName 'bin') + ';' + $env:Path
    }
}
if ((Java-Major) -lt 21) { Fail 'Java 21 or newer is still not found on PATH' }
Ok ((cmd /c "java -version 2>&1") | Select-Object -First 1)

# ------------------------------------------------------------------ 3. Maven
Step "Maven"
if (-not (Have mvn)) {
    $mvnCmd = Join-Path $MavenHome 'bin\mvn.cmd'
    if (-not (Test-Path $mvnCmd)) {
        if ($NoInstall) { Fail 'Maven is missing (run without -NoInstall to download it)' }
        $url = "https://archive.apache.org/dist/maven/maven-3/$MavenVersion/binaries/apache-maven-$MavenVersion-bin.zip"
        $zip = Join-Path $env:TEMP "apache-maven-$MavenVersion-bin.zip"
        Write-Host "   downloading Maven $MavenVersion ..."
        Invoke-WebRequest $url -OutFile $zip -UseBasicParsing
        $parent = Split-Path $MavenHome
        New-Item -ItemType Directory -Force $parent | Out-Null
        Expand-Archive $zip -DestinationPath $parent -Force
        Remove-Item $zip
    }
    Add-UserPath (Join-Path $MavenHome 'bin')
}
Ok ((& mvn -v) | Select-Object -First 1)

# ------------------------------------------------------------------ 4. Python (only for sim/)
Step 'Python packages from requirements.txt (only for sim/)'
function Find-Python {
    foreach ($p in 'py', 'python') {
        if (Have $p) {
            # "python" can be the Microsoft Store stub, which does not run anything
            if ((Quiet $p @('-c', 'import sys')) -eq 0) { return $p }
        }
    }
    return $null
}
$py = Find-Python
if (-not $py -and -not $NoInstall) {
    Winget-Install 'Python.Python.3.12'
    $py = Find-Python
}
if ($py) {
    & $py -m pip install --upgrade --quiet -r (Join-Path $Root 'requirements.txt')
    if ($LASTEXITCODE -eq 0) { Ok ((& $py --version) + ', requirements installed') }
    else { Warn 'pip failed; sim/sim_1000.py needs matplotlib, everything else still works' }
} else {
    Warn 'Python not found; only sim/ needs it, the engine and app do not'
}

# ------------------------------------------------------------------ 5. engine + tests
Step 'Build the engine and run the tests'
Push-Location $Root
try {
    cmake -S . -B build -G Ninja
    if ($LASTEXITCODE -ne 0) { Fail 'cmake configure (if build\ came from another computer, delete it and run again)' }
    cmake --build build
    if ($LASTEXITCODE -ne 0) { Fail 'cmake build' }
    $tests = @(Get-ChildItem 'build\test_*.exe')
    $failed = @()
    foreach ($t in $tests) {
        if ((Quiet $t.FullName @()) -ne 0) { $failed += $t.Name }
    }
    if ($failed.Count -gt 0) { Fail ("tests failed: " + ($failed -join ', ')) }
    Ok "$($tests.Count) tests passed, engine at build\peer.exe"
} finally { Pop-Location }

# ------------------------------------------------------------------ 6. app
Step 'App: download JavaFX and Gson, compile'
Push-Location (Join-Path $Root 'app')
try {
    mvn -q compile
    if ($LASTEXITCODE -ne 0) { Fail 'mvn compile' }
    Ok 'app compiled (start it with: cd app; mvn javafx:run)'
} finally { Pop-Location }

# ------------------------------------------------------------------ 7. firewall
Step 'Windows Firewall rule for peer.exe (needed for two computers)'
$exe = Join-Path $Root 'build\peer.exe'
$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
          [Security.Principal.WindowsBuiltInRole]::Administrator)
if ($admin) {
    Get-NetFirewallRule -DisplayName 'cn-cep peer' -ErrorAction SilentlyContinue | Remove-NetFirewallRule
    New-NetFirewallRule -DisplayName 'cn-cep peer' -Direction Inbound -Program $exe -Protocol UDP -Action Allow -Profile Any | Out-Null
    Ok "inbound UDP allowed for $exe"
} else {
    Warn 'not running as administrator, rule skipped. One computer is fine without it.'
    Write-Host "   For two computers, run this once in an administrator PowerShell:"
    Write-Host "   New-NetFirewallRule -DisplayName 'cn-cep peer' -Direction Inbound -Program '$exe' -Protocol UDP -Action Allow"
}

Write-Host "`nAll done. Open a NEW terminal so the PATH changes apply everywhere." -ForegroundColor Green
Write-Host "Start the app:   cd app; mvn javafx:run"
