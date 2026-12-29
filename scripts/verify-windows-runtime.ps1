[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"

function Restore-ProcessEnvironment([hashtable] $Saved)
{
    foreach ($name in $Saved.Keys)
    {
        $value = $Saved[$name]
        if ($null -eq $value)
        {
            [Environment]::SetEnvironmentVariable($name, $null, "Process")
        }
        else
        {
            [Environment]::SetEnvironmentVariable($name, $value, "Process")
        }
    }
}

if (-not [Environment]::Is64BitOperatingSystem -or -not [Environment]::Is64BitProcess)
{
    throw "Run this check from 64-bit PowerShell on 64-bit Windows."
}

$javaHome = $env:JAVA_HOME
if ([string]::IsNullOrWhiteSpace($javaHome))
{
    throw "JAVA_HOME must identify the installed Windows x64 JDK 21."
}

$javaExe = Join-Path $javaHome "bin\java.exe"
$jvmDll = Join-Path $javaHome "bin\server\jvm.dll"
if (-not (Test-Path -LiteralPath $javaExe -PathType Leaf) -or
    -not (Test-Path -LiteralPath $jvmDll -PathType Leaf))
{
    throw "JAVA_HOME does not contain bin\java.exe and bin\server\jvm.dll."
}

$previousPreference = $ErrorActionPreference
$ErrorActionPreference = "Continue"
try
{
    $javaVersion = & $javaExe -version 2>&1
    $javaExitCode = $LASTEXITCODE
}
finally
{
    $ErrorActionPreference = $previousPreference
}
$javaVersionText = ($javaVersion | ForEach-Object { $_.ToString() }) -join [Environment]::NewLine
if ($javaExitCode -ne 0 -or $javaVersionText -notmatch 'version "21(?:\.|")')
{
    throw "Expected Windows JDK 21. Detected: $javaVersionText"
}

$repositoryRoot = Split-Path -Parent $PSScriptRoot
$productExe = Join-Path $repositoryRoot "build\release\bin\ckarta.exe"
$configFile = Join-Path $repositoryRoot "build\release\ckarta.conf"
if (-not (Test-Path -LiteralPath $productExe -PathType Leaf) -or
    -not (Test-Path -LiteralPath $configFile -PathType Leaf))
{
    throw "Release build is missing. Run 'bash scripts/build.sh release' first."
}

$names = @("PATH", "JAVA_HOME", "MSYSTEM", "MINGW_PREFIX")
$saved = @{}
foreach ($name in $names)
{
    $saved[$name] = [Environment]::GetEnvironmentVariable($name, "Process")
}

try
{
    $env:JAVA_HOME = $javaHome
    $env:PATH = Join-Path $env:SystemRoot "System32"
    Remove-Item Env:MSYSTEM -ErrorAction SilentlyContinue
    Remove-Item Env:MINGW_PREFIX -ErrorAction SilentlyContinue

    Push-Location (Split-Path -Parent $productExe)
    try
    {
        $previousPreference = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        try
        {
            $output = & $productExe -c $configFile 2>&1
            $exitCode = $LASTEXITCODE
        }
        finally
        {
            $ErrorActionPreference = $previousPreference
        }
    }
    finally
    {
        Pop-Location
    }

    $outputText = ($output | ForEach-Object { $_.ToString() }) -join [Environment]::NewLine
    if (-not [string]::IsNullOrWhiteSpace($outputText))
    {
        Write-Output $outputText
    }
    if ($exitCode -ne 0)
    {
        throw "Release smoke exited with code $exitCode under the isolated PATH."
    }
    if ($outputText -notmatch '(?m)^CKARTA_SMOKE_OK$')
    {
        throw "Release smoke did not emit CKARTA_SMOKE_OK."
    }

    Write-Output "CKARTA_CLEAN_PATH_SMOKE_OK jdk=21"
}
finally
{
    Restore-ProcessEnvironment $saved
}
