# run_peers.ps1: start N peers on this computer, each in its own window.
# usage:  .\sim\run_peers.ps1 -Count 4
# stop:   .\sim\stop_peers.ps1

param([int]$Count = 3)

$exe = Join-Path $PSScriptRoot "..\build\peer.exe"
if (-not (Test-Path $exe)) {
    Write-Host "peer.exe not found. Build first: cmake --build build"
    exit 1
}

for ($i = 1; $i -le $Count; $i++) {
    $port = 5000 + $i
    $peerArgs = "--name peer$i --port $port"
    if ($i -gt 1) {
        $peerArgs += " --join 127.0.0.1:5001"   # every new peer joins through peer1
    }
    Start-Process -FilePath $exe -ArgumentList $peerArgs
    Write-Host "started peer$i on port $port"
    Start-Sleep -Milliseconds 300
}