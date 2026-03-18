[CmdletBinding()]
param(
    [string]$OutputDirectory = "output",
    [string]$EnvironmentName = "native",
    [switch]$SkipBuild,
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'

function Invoke-Step {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Message,

        [Parameter(Mandatory = $true)]
        [scriptblock]$Action
    )

    Write-Host "==> $Message" -ForegroundColor Cyan
    & $Action
}

$specRoot = $PSScriptRoot
$projectRoot = Split-Path -Parent (Split-Path -Parent $specRoot)
$resolvedOutputDirectory = if ([System.IO.Path]::IsPathRooted($OutputDirectory)) {
    $OutputDirectory
}
else {
    Join-Path $specRoot $OutputDirectory
}

$simulatorPath = Join-Path $projectRoot ".pio\build\$EnvironmentName\program.exe"
$specFiles = Get-ChildItem -Path $specRoot -Filter *.json | Sort-Object Name

if ($specFiles.Count -eq 0) {
    throw "No simulator spec JSON files were found under $specRoot"
}

if (-not (Get-Command pio -ErrorAction SilentlyContinue)) {
    throw "PlatformIO CLI 'pio' was not found on PATH."
}

New-Item -ItemType Directory -Path $resolvedOutputDirectory -Force | Out-Null

if ($Clean) {
    Invoke-Step -Message "Cleaning existing simulator outputs in $resolvedOutputDirectory" -Action {
        Get-ChildItem -Path $resolvedOutputDirectory -Filter *.bin -ErrorAction SilentlyContinue | Remove-Item -Force
    }
}

Push-Location $projectRoot
try {
    if (-not $SkipBuild) {
        Invoke-Step -Message "Building PlatformIO environment '$EnvironmentName'" -Action {
            & pio run -e $EnvironmentName
            if ($LASTEXITCODE -ne 0) {
                throw "pio run failed with exit code $LASTEXITCODE"
            }
        }
    }

    if (-not (Test-Path -LiteralPath $simulatorPath)) {
        throw "Simulator executable not found at $simulatorPath"
    }

    $generatedFiles = New-Object System.Collections.Generic.List[string]

    foreach ($specFile in $specFiles) {
        $baseName = [System.IO.Path]::GetFileNameWithoutExtension($specFile.Name)
        $requestedOutputPath = Join-Path $resolvedOutputDirectory ($baseName + ".bin")

        Get-ChildItem -Path $resolvedOutputDirectory -Filter ($baseName + "*.bin") -ErrorAction SilentlyContinue | Remove-Item -Force

        Invoke-Step -Message "Simulating $($specFile.Name)" -Action {
            & $simulatorPath simulate $specFile.FullName $requestedOutputPath
            if ($LASTEXITCODE -ne 0) {
                throw "Simulator failed for $($specFile.Name) with exit code $LASTEXITCODE"
            }
        }

        $specOutputs = Get-ChildItem -Path $resolvedOutputDirectory -Filter ($baseName + "*.bin") | Sort-Object Name
        if ($specOutputs.Count -eq 0) {
            throw "Simulator completed but produced no .bin files for $($specFile.Name)"
        }

        foreach ($specOutput in $specOutputs) {
            $generatedFiles.Add($specOutput.FullName) | Out-Null
        }
    }

    Write-Host ""
    Write-Host "Generated simulator outputs:" -ForegroundColor Green
    Get-ChildItem -Path $resolvedOutputDirectory -Filter *.bin | Sort-Object Name |
        Select-Object Name, Length |
        Format-Table -AutoSize
}
finally {
    Pop-Location
}