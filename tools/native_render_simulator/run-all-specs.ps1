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

function Get-RelativePath {
    param(
        [Parameter(Mandatory = $true)]
        [string]$BasePath,

        [Parameter(Mandatory = $true)]
        [string]$TargetPath
    )

    $baseUri = [System.Uri]((Resolve-Path -LiteralPath $BasePath).Path.TrimEnd('\') + '\')
    $targetUri = [System.Uri](Resolve-Path -LiteralPath $TargetPath).Path
    $relativeUri = $baseUri.MakeRelativeUri($targetUri)
    return [System.Uri]::UnescapeDataString($relativeUri.ToString()).Replace('/', '\')
}

$specRoot = $PSScriptRoot
$projectRoot = Split-Path -Parent (Split-Path -Parent $specRoot)
$specSearchRoot = Join-Path $specRoot "specs"
$resolvedOutputDirectory = if ([System.IO.Path]::IsPathRooted($OutputDirectory)) {
    $OutputDirectory
}
else {
    Join-Path $specRoot $OutputDirectory
}

$simulatorPath = Join-Path $projectRoot ".pio\build\$EnvironmentName\program.exe"
$specDiscoveryRoot = if (Test-Path -LiteralPath $specSearchRoot) {
    $specSearchRoot
}
else {
    $specRoot
}

$specFiles = Get-ChildItem -Path $specDiscoveryRoot -Filter *.json -Recurse | Sort-Object FullName

if ($specFiles.Count -eq 0) {
    throw "No simulator spec JSON files were found under $specDiscoveryRoot"
}

if (-not (Get-Command pio -ErrorAction SilentlyContinue)) {
    throw "PlatformIO CLI 'pio' was not found on PATH."
}

New-Item -ItemType Directory -Path $resolvedOutputDirectory -Force | Out-Null

if ($Clean) {
    Invoke-Step -Message "Cleaning existing simulator outputs in $resolvedOutputDirectory" -Action {
        Get-ChildItem -Path $resolvedOutputDirectory -Filter *.bin -Recurse -ErrorAction SilentlyContinue | Remove-Item -Force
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
        $relativeSpecPath = Get-RelativePath -BasePath $specDiscoveryRoot -TargetPath $specFile.FullName
        $relativeSpecDirectory = Split-Path -Parent $relativeSpecPath
        $baseName = [System.IO.Path]::GetFileNameWithoutExtension($specFile.Name)
        $outputDirectoryForSpec = if ([string]::IsNullOrWhiteSpace($relativeSpecDirectory)) {
            $resolvedOutputDirectory
        }
        else {
            Join-Path $resolvedOutputDirectory $relativeSpecDirectory
        }
        $requestedOutputPath = Join-Path $outputDirectoryForSpec ($baseName + ".bin")

        New-Item -ItemType Directory -Path $outputDirectoryForSpec -Force | Out-Null

        Get-ChildItem -Path $outputDirectoryForSpec -Filter ($baseName + "*.bin") -ErrorAction SilentlyContinue | Remove-Item -Force

        Invoke-Step -Message "Simulating $relativeSpecPath" -Action {
            & $simulatorPath simulate $specFile.FullName $requestedOutputPath
            if ($LASTEXITCODE -ne 0) {
                throw "Simulator failed for $relativeSpecPath with exit code $LASTEXITCODE"
            }
        }

        $specOutputs = Get-ChildItem -Path $outputDirectoryForSpec -Filter ($baseName + "*.bin") | Sort-Object Name
        if ($specOutputs.Count -eq 0) {
            throw "Simulator completed but produced no .bin files for $relativeSpecPath"
        }

        foreach ($specOutput in $specOutputs) {
            $generatedFiles.Add($specOutput.FullName) | Out-Null
        }
    }

    Write-Host ""
    Write-Host "Generated simulator outputs:" -ForegroundColor Green
    Get-ChildItem -Path $resolvedOutputDirectory -Filter *.bin -Recurse | Sort-Object FullName |
        Select-Object FullName, Length |
        Format-Table -AutoSize
}
finally {
    Pop-Location
}