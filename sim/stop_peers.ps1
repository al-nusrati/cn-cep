# stop_peers.ps1: close every running peer.exe
Get-Process peer -ErrorAction SilentlyContinue | Stop-Process
Write-Host "all peers stopped"