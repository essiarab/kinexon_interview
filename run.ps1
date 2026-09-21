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

    [switch]$Fifa,

    [switch]$Nba,

    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$RemainingArgs
)

$argsList = @()
if ($Viewer) {
    $argsList += "--viewer"
}
if ($Fifa) {
    $argsList += "--fifa"
}
if ($Nba) {
    $argsList += "--nba"
}
if ($RemainingArgs) {
    $argsList += $RemainingArgs
}

Write-Host "==> Executing in WSL: ./run.sh $argsList" -ForegroundColor Cyan
# --exec runs bash directly instead of through the Linux default shell, so arguments are passed
# verbatim: without it, $(...) and backticks in arguments would be evaluated (command injection).
wsl --cd "$PSScriptRoot" --exec bash ./run.sh @argsList
