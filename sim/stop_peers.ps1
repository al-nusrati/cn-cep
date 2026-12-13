# stop_peers.ps1: kill running peer.exe processes, like a crash (no "quit" is sent).
# usage:  .\sim\stop_peers.ps1              kill every peer
#         .\sim\stop_peers.ps1 -Port 5002   kill only the peer on port 5002
# The other peers notice after about 2 seconds and show "left (no answer)".

param([int]$Port = 0)

$peers = Get-CimInstance Win32_Process -Filter "Name='peer.exe'"
if ($Port -ne 0) {
    $peers = $peers | Where-Object { $_.CommandLine -match "--port $Port\b" }
}

if (-not $peers) {
    Write-Host "no matching peer.exe is running"
    exit 0
}

foreach ($p in $peers) {
    Stop-Process -Id $p.ProcessId -Force
    Write-Host "killed peer.exe (pid $($p.ProcessId)): $($p.CommandLine)"
}