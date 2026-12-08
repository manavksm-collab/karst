param(
  [string]$Project = "$env:USERPROFILE\OneDrive\Documents\Unreal Projects\FOOTie\FOOTie.uproject",
  [string]$Engine = "C:\Users\manav\Epic Games\UE_5.8",
  [ValidateSet("Development", "Shipping")][string]$Config = "Shipping",
  [string]$Out = "$env:USERPROFILE\FOOTieBuild$Config",
  [int[]]$Qualities = @(3, 2, 1, 0),
  [int]$Seconds = 45,
  [switch]$SkipPackage
)
# Packages FOOTie for Win64 (staging kept outside OneDrive, which locks the staging folder), then runs the built-in
# benchmark at each graphics level: a CPU v CPU match, timed after a 10 s warm-up, results in footie_bench.txt.
if (!$SkipPackage) {
  & "$Engine\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Project" -noP4 -platform=Win64 "-clientconfig=$Config" `
    -build -cook -iterate -stage -pak -iostore -archive "-stagingdirectory=$Out-Stage" "-archivedirectory=$Out" -utf8output -unattended
  if ($LASTEXITCODE -ne 0) { "packaging failed ($LASTEXITCODE)"; exit $LASTEXITCODE }
}
$Exe = Join-Path $Out "Windows\FOOTie.exe"
$Result = if ($Config -eq "Shipping") { Join-Path $env:LOCALAPPDATA "FOOTie\Saved\footie_bench.txt" } else { Join-Path $Out "Windows\FOOTie\Saved\footie_bench.txt" }
$Names = @("Performance", "Balanced", "High", "Ultra")
foreach ($q in $Qualities) {
  Remove-Item $Result -ErrorAction SilentlyContinue
  $p = Start-Process $Exe -ArgumentList "-FootieBench=$Seconds -FootieQuality=$q -windowed -ResX=1920 -ResY=1080" -PassThru
  if (!$p.WaitForExit(($Seconds + 240) * 1000)) { $p.Kill() }
  "== $($Names[$q])"
  if (Test-Path $Result) { Get-Content $Result } else { "no result" }
}
