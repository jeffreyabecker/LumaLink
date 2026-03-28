[CmdletBinding()]
param(
    # Wildcard filter against spec relative path or base name.
    # Examples: 'colorloop*', 'fire-module', 'wled-fire-fill'
    # Default: run all specs.
    [string]$Spec = "",

    [string]$OutputDirectory = "output",
    [string]$EnvironmentName = "native_simulator",

    # Opt-in flags; by default no build and no clean.
    [switch]$Build,
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'

throw @"
The native render simulator helper script is deprecated.

The `native_simulator` PlatformIO environment is being removed and this script
should no longer be used for new work.

Use one of the supported lanes instead:
    - `pio run -e native_app` for the host runtime
    - `pio test -e native_tests` for host-side verification

If simulator artifact generation still matters, move that workflow onto a
supported target before re-enabling this script.
"@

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

function Get-RunOutputDirectory {
    param(
        [Parameter(Mandatory = $true)]
        [string]$RootDirectory,

        [Parameter(Mandatory = $true)]
        [string]$RelativeSpecDirectory,

        [Parameter(Mandatory = $true)]
        [string]$SpecBaseName,

        [Parameter(Mandatory = $true)]
        [string]$Timestamp
    )

    $specDirectory = if ([string]::IsNullOrWhiteSpace($RelativeSpecDirectory)) {
        Join-Path $RootDirectory $SpecBaseName
    }
    else {
        Join-Path (Join-Path $RootDirectory $RelativeSpecDirectory) $SpecBaseName
    }

    return Join-Path $specDirectory $Timestamp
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

$timestamp = Get-Date -Format 'yyyyMMdd-HHmmss'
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

if (-not [string]::IsNullOrWhiteSpace($Spec)) {
    $pattern = if ($Spec -notmatch '\*|\?') { "*$Spec*" } else { $Spec }
    $specFiles = $specFiles | Where-Object {
        $rel = Get-RelativePath -BasePath $specDiscoveryRoot -TargetPath $_.FullName
        ($rel -like $pattern) -or ($_.BaseName -like $pattern)
    }
    if ($specFiles.Count -eq 0) {
        throw "No simulator spec JSON files matched the filter '$Spec' under $specDiscoveryRoot"
    }
    Write-Host "Spec filter '$Spec' matched $($specFiles.Count) file(s)." -ForegroundColor DarkCyan
}
elseif ($specFiles.Count -eq 0) {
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
    if ($Build) {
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
        $outputDirectoryForSpec = Get-RunOutputDirectory -RootDirectory $resolvedOutputDirectory -RelativeSpecDirectory $relativeSpecDirectory -SpecBaseName $baseName -Timestamp $timestamp
        $requestedOutputPath = Join-Path $outputDirectoryForSpec "output.bin"

        New-Item -ItemType Directory -Path $outputDirectoryForSpec -Force | Out-Null

        Invoke-Step -Message "Simulating $relativeSpecPath" -Action {
            & $simulatorPath simulate $specFile.FullName $requestedOutputPath
            if ($LASTEXITCODE -ne 0) {
                throw "Simulator failed for $relativeSpecPath with exit code $LASTEXITCODE"
            }
        }

        $specOutputs = Get-ChildItem -Path $outputDirectoryForSpec -Filter "output*.bin" | Sort-Object Name
        if ($specOutputs.Count -eq 0) {
            throw "Simulator completed but produced no .bin files for $relativeSpecPath"
        }

        foreach ($specOutput in $specOutputs) {
            if ($specOutput.Name -ceq 'output.bin') {
                $generatedFiles.Add($specOutput.FullName) | Out-Null
                continue
            }

            if ($specOutput.BaseName.StartsWith('output-')) {
                $runName = $specOutput.BaseName.Substring('output-'.Length)
                $runOutputDirectory = Join-Path $outputDirectoryForSpec $runName
                $finalOutputPath = Join-Path $runOutputDirectory 'output.bin'

                New-Item -ItemType Directory -Path $runOutputDirectory -Force | Out-Null
                Move-Item -LiteralPath $specOutput.FullName -Destination $finalOutputPath -Force
                $generatedFiles.Add($finalOutputPath) | Out-Null
                continue
            }

            $generatedFiles.Add($specOutput.FullName) | Out-Null
        }
    }

    Write-Host ""
    Write-Host "Generated simulator outputs ($timestamp):" -ForegroundColor Green
    $generatedFiles |
        Sort-Object |
        ForEach-Object {
            Get-Item -LiteralPath $_
        } |
        Select-Object FullName, Length |
        Format-Table -AutoSize
}
finally {
    Pop-Location
}
