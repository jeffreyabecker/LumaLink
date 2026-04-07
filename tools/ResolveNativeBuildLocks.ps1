param(
    [string]$Path = ".pio/build/native",
    [switch]$Kill,
    [switch]$Clean,
    [int]$RetryCount = 3,
    [int]$RetryDelayMs = 500
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

if (-not ("LumaLink.NativeBuildLocks.RestartManager" -as [type]))
{
    Add-Type -Language CSharp @"
using System;
using System.Runtime.InteropServices;
using FILETIME = System.Runtime.InteropServices.ComTypes.FILETIME;

namespace LumaLink.NativeBuildLocks
{
    public enum RmAppType
    {
        Unknown = 0,
        MainWindow = 1,
        OtherWindow = 2,
        Service = 3,
        Explorer = 4,
        Console = 5,
        Critical = 1000
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct RmUniqueProcess
    {
        public int ProcessId;
        public FILETIME ProcessStartTime;
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct RmProcessInfo
    {
        public RmUniqueProcess Process;

        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)]
        public string AppName;

        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 64)]
        public string ServiceShortName;

        public RmAppType ApplicationType;
        public uint AppStatus;
        public uint SessionId;

        [MarshalAs(UnmanagedType.Bool)]
        public bool Restartable;
    }

    public static class RestartManager
    {
        public const int ErrorMoreData = 234;

        [DllImport("rstrtmgr.dll", CharSet = CharSet.Unicode)]
        public static extern int RmStartSession(out uint sessionHandle, int sessionFlags, string sessionKey);

        [DllImport("rstrtmgr.dll")]
        public static extern int RmEndSession(uint sessionHandle);

        [DllImport("rstrtmgr.dll", CharSet = CharSet.Unicode)]
        public static extern int RmRegisterResources(
            uint sessionHandle,
            uint fileCount,
            string[] fileNames,
            uint applicationCount,
            IntPtr applications,
            uint serviceCount,
            string[] serviceNames);

        [DllImport("rstrtmgr.dll", CharSet = CharSet.Unicode)]
        public static extern int RmGetList(
            uint sessionHandle,
            out uint processInfoNeeded,
            ref uint processInfoCount,
            [In, Out] RmProcessInfo[] processInfo,
            ref uint rebootReasons);
    }
}
"@
}

function Convert-FileTimeToDateTimeUtc
{
    param(
        [Parameter(Mandatory = $true)]
        [System.Runtime.InteropServices.ComTypes.FILETIME]$FileTime
    )

    $highPart = [int64]$FileTime.dwHighDateTime -shl 32
    $lowPart = [uint32]$FileTime.dwLowDateTime
    $ticks = $highPart -bor $lowPart

    if ($ticks -le 0)
    {
        return $null
    }

    return [DateTime]::FromFileTimeUtc($ticks)
}

function Get-LockingProcesses
{
    param(
        [Parameter(Mandatory = $true)]
        [string]$TargetPath
    )

    $resolvedPath = Resolve-Path -LiteralPath $TargetPath -ErrorAction Stop
    $resolvedItem = Get-Item -LiteralPath $resolvedPath -ErrorAction Stop
    $resourcePaths = @()

    if ($resolvedItem.PSIsContainer)
    {
        $resourcePaths = @(
            Get-ChildItem -LiteralPath $resolvedItem.FullName -File -Recurse -Force -ErrorAction Stop |
                Select-Object -ExpandProperty FullName
        )

        if ($resourcePaths.Count -eq 0)
        {
            return @()
        }
    }
    else
    {
        $resourcePaths = @($resolvedItem.FullName)
    }

    $sessionHandle = 0
    $sessionKey = [Guid]::NewGuid().ToString()
    $startResult = [LumaLink.NativeBuildLocks.RestartManager]::RmStartSession([ref]$sessionHandle, 0, $sessionKey)

    if ($startResult -ne 0)
    {
        throw "RmStartSession failed with error code $startResult."
    }

    try
    {
        $registerResult = [LumaLink.NativeBuildLocks.RestartManager]::RmRegisterResources(
            $sessionHandle,
            [uint32]$resourcePaths.Count,
            $resourcePaths,
            0,
            [IntPtr]::Zero,
            0,
            $null)

        if ($registerResult -ne 0)
        {
            throw "RmRegisterResources failed with error code $registerResult."
        }

        $needed = [uint32]0
        $count = [uint32]0
        $rebootReasons = [uint32]0
        $result = [LumaLink.NativeBuildLocks.RestartManager]::RmGetList(
            $sessionHandle,
            [ref]$needed,
            [ref]$count,
            $null,
            [ref]$rebootReasons)

        if ($result -ne 0 -and $result -ne [LumaLink.NativeBuildLocks.RestartManager]::ErrorMoreData)
        {
            throw "RmGetList failed with error code $result."
        }

        if ($needed -eq 0)
        {
            return @()
        }

        $processInfo = New-Object LumaLink.NativeBuildLocks.RmProcessInfo[] $needed
        $count = $needed
        $result = [LumaLink.NativeBuildLocks.RestartManager]::RmGetList(
            $sessionHandle,
            [ref]$needed,
            [ref]$count,
            $processInfo,
            [ref]$rebootReasons)

        if ($result -ne 0)
        {
            throw "RmGetList returned error code $result while retrieving process details."
        }

        $records = @()
        for ($index = 0; $index -lt $count; $index++)
        {
            $entry = $processInfo[$index]
            $startTimeUtc = Convert-FileTimeToDateTimeUtc -FileTime $entry.Process.ProcessStartTime
            $process = Get-Process -Id $entry.Process.ProcessId -ErrorAction SilentlyContinue
            $processPath = $null
            $processStartTime = $null

            if ($null -ne $process)
            {
                try
                {
                    $processPath = $process.Path
                }
                catch
                {
                    $processPath = $null
                }

                try
                {
                    $processStartTime = $process.StartTime.ToUniversalTime()
                }
                catch
                {
                    $processStartTime = $null
                }
            }

            $records += [pscustomobject]@{
                ProcessId = $entry.Process.ProcessId
                AppName = $entry.AppName
                ServiceShortName = $entry.ServiceShortName
                ApplicationType = $entry.ApplicationType.ToString()
                Restartable = $entry.Restartable
                RestartManagerStartTimeUtc = $startTimeUtc
                CurrentProcessStartTimeUtc = $processStartTime
                ProcessPath = $processPath
            }
        }

        return $records | Sort-Object ProcessId -Unique
    }
    finally
    {
        [void][LumaLink.NativeBuildLocks.RestartManager]::RmEndSession($sessionHandle)
    }
}

function Stop-LockingProcesses
{
    param(
        [Parameter(Mandatory = $true)]
        [object[]]$Processes
    )

    foreach ($processInfo in $Processes)
    {
        if ($processInfo.ProcessId -eq $PID)
        {
            Write-Warning "Skipping current PowerShell process $PID."
            continue
        }

        try
        {
            Stop-Process -Id $processInfo.ProcessId -Force -ErrorAction Stop
            Write-Host "Stopped process $($processInfo.ProcessId) [$($processInfo.AppName)]"
        }
        catch
        {
            Write-Warning "Failed to stop process $($processInfo.ProcessId): $($_.Exception.Message)"
        }
    }
}

function Write-LockingProcesses
{
    param(
        [AllowEmptyCollection()]
        [object[]]$Processes,

        [Parameter(Mandatory = $true)]
        [string]$TargetPath
    )

    if ($null -eq $Processes -or $Processes.Count -eq 0)
    {
        Write-Host "No locking processes found for $TargetPath"
        return
    }

    Write-Host "Locking processes for ${TargetPath}:"
    $Processes |
        Select-Object ProcessId, AppName, ApplicationType, Restartable, ProcessPath |
        Format-Table -AutoSize |
        Out-String |
        Write-Host
}

$targetPath = $Path
if (-not (Test-Path -LiteralPath $targetPath))
{
    Write-Host "Target path does not exist: $targetPath"
    exit 0
}

$lockingProcesses = @(Get-LockingProcesses -TargetPath $targetPath)
Write-LockingProcesses -Processes $lockingProcesses -TargetPath $targetPath

if ($Kill -and $lockingProcesses.Count -gt 0)
{
    Stop-LockingProcesses -Processes $lockingProcesses

    for ($attempt = 1; $attempt -le $RetryCount; $attempt++)
    {
        Start-Sleep -Milliseconds $RetryDelayMs
        $lockingProcesses = @(Get-LockingProcesses -TargetPath $targetPath)
        if ($lockingProcesses.Count -eq 0)
        {
            break
        }
    }

    Write-LockingProcesses -Processes $lockingProcesses -TargetPath $targetPath
}

if ($Clean)
{
    if ($lockingProcesses.Count -gt 0)
    {
        Write-Error "Cannot clean $targetPath while locks remain."
    }

    Remove-Item -LiteralPath $targetPath -Recurse -Force
    Write-Host "Removed $targetPath"
}

if ($lockingProcesses.Count -gt 0)
{
    exit 2
}

exit 0