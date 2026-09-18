<#
.SYNOPSIS
    Convenience PowerShell runner for Kinexon on Windows (forwards to WSL).
.EXAMPLE
    .\run.ps1              # Run Simple Generator + Subscriber in WSL
    .\run.ps1 -Viewer      # Run Simple Generator + Simple Viewer (GUI) in WSL
#>
param(
    [Alias("v")]
    [switch]$Viewer,

    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$RemainingArgs
)

$argsList = @()
if ($Viewer) {
    $argsList += "--viewer"
}
if ($RemainingArgs) {
    $argsList += $RemainingArgs
}

$cmd = "cd /mnt/c/Users/essia/Kinexon/kinexon && ./run.sh " + ($argsList -join " ")
Write-Host "==> Executing in WSL: $cmd" -ForegroundColor Cyan
wsl bash -c $cmd
