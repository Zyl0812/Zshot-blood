#Requires -Version 5.1
<#
.SYNOPSIS
    Build, check, test, lint, and optionally stamp PE icon for the Blood Zshot rewrite.
.EXAMPLE
    .\build.ps1 -Check -Test
    .\build.ps1 -Mode size -StampIcon
    .\build.ps1 -Mode speed
#>
[CmdletBinding()]
param(
    [ValidateSet("size", "speed", "release", "dev")]
    [string]$Mode = "size",
    [string]$Out = "",
    [switch]$Check,
    [switch]$Test,
    [switch]$Lint,
    [switch]$StampIcon,
    [switch]$NoBuild
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$DistDir = Join-Path $Root "dist"

function Resolve-BloodExe {
    $cmd = Get-Command blood -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $local = Join-Path $env:LOCALAPPDATA "Programs\Blood\bin\blood.exe"
    if (Test-Path $local) { return $local }
    throw "blood.exe not found on PATH or at $local"
}

function Stamp-PeIconFromIco {
    param(
        [Parameter(Mandatory=$true)][string]$ExePath,
        [Parameter(Mandatory=$true)][string]$IcoPath
    )
    if (-not (Test-Path $IcoPath)) { throw "Icon file not found: $IcoPath" }
    $ico = [System.IO.File]::ReadAllBytes($IcoPath)
    if ($ico.Length -lt 6) { throw "Invalid ICO file" }
    $count = [BitConverter]::ToUInt16($ico, 4)
    if ($count -eq 0) { throw "ICO has 0 images" }

    # Build GRPICONDIR (6 bytes header + 14 bytes per GRPICONDIRENTRY)
    $grp = New-Object byte[] (6 + 14 * $count)
    [Array]::Copy($ico, 0, $grp, 0, 6)
    $images = New-Object System.Collections.Generic.List[object]
    for ($i = 0; $i -lt $count; $i++) {
        $srcOff = 6 + 16 * $i
        $dstOff = 6 + 14 * $i
        [Array]::Copy($ico, $srcOff, $grp, $dstOff, 12)
        $id = [uint16]($i + 1)
        $idBytes = [BitConverter]::GetBytes($id)
        $grp[$dstOff + 12] = $idBytes[0]
        $grp[$dstOff + 13] = $idBytes[1]
        $imgSize = [BitConverter]::ToUInt32($ico, $srcOff + 8)
        $imgOff  = [BitConverter]::ToUInt32($ico, $srcOff + 12)
        $imgData = New-Object byte[] $imgSize
        [Array]::Copy($ico, $imgOff, $imgData, 0, $imgSize)
        $images.Add([pscustomobject]@{ Id = $id; Data = $imgData })
    }

    if (-not ("ZshotPeRes" -as [type])) {
        Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class ZshotPeRes {
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    public static extern IntPtr BeginUpdateResourceW(string pFileName, bool bDeleteExistingResources);
    [DllImport("kernel32.dll", SetLastError=true)]
    public static extern bool UpdateResourceW(IntPtr hUpdate, IntPtr lpType, IntPtr lpName, ushort wLanguage, byte[] lpData, uint cbData);
    [DllImport("kernel32.dll", SetLastError=true)]
    public static extern bool EndUpdateResourceW(IntPtr hUpdate, bool fDiscard);
}
"@
    }

    $hUpd = [ZshotPeRes]::BeginUpdateResourceW($ExePath, $false)
    if ($hUpd -eq [IntPtr]::Zero) { throw "BeginUpdateResourceW failed for $ExePath" }
    $ok = $false
    try {
        # RT_ICON = 3, RT_GROUP_ICON = 14, LANG_EN_US = 0x0409
        foreach ($img in $images) {
            if (-not [ZshotPeRes]::UpdateResourceW($hUpd, [IntPtr]3, [IntPtr]$img.Id, 0x0409, $img.Data, [uint32]$img.Data.Length)) {
                throw "UpdateResourceW(RT_ICON $($img.Id)) failed"
            }
        }
        if (-not [ZshotPeRes]::UpdateResourceW($hUpd, [IntPtr]14, [IntPtr]1, 0x0409, $grp, [uint32]$grp.Length)) {
            throw "UpdateResourceW(RT_GROUP_ICON 1) failed"
        }
        $ok = $true
    } finally {
        if (-not [ZshotPeRes]::EndUpdateResourceW($hUpd, (-not $ok))) {
            if ($ok) { throw "EndUpdateResourceW commit failed" }
        }
    }
}

$Blood = Resolve-BloodExe
Push-Location $Root
try {
    if ($Check) {
        Write-Host "[blood check]"
        & $Blood check
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    if ($Test) {
        Write-Host "[blood test]"
        & $Blood test
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    if ($Lint) {
        Write-Host "[blood lint]"
        & $Blood lint
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    if ($NoBuild) { return }

    New-Item -ItemType Directory -Force -Path $DistDir | Out-Null
    $OutPath = if ($Out -ne "") { $Out } else {
        switch ($Mode) {
            "size"    { Join-Path $DistDir "Zshot.exe" }
            "speed"   { Join-Path $DistDir "Zshot-speed.exe" }
            "release" { Join-Path $DistDir "Zshot-release.exe" }
            "dev"     { Join-Path $DistDir "Zshot-dev.exe" }
        }
    }

    $buildArgs = switch ($Mode) {
        "size"    { @("build", "app.main", "--opt", "z", "--lto", "full", "-o", $OutPath) }
        "speed"   { @("build", "app.main", "--opt", "3", "--lto", "thin", "-o", $OutPath) }
        "release" { @("build", "app.main", "-o", $OutPath) }
        "dev"     { @("build", "app.main", "--dev", "-o", $OutPath) }
    }

    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    Write-Host "[blood $($buildArgs -join ' ')]"
    & $Blood @buildArgs
    $rc = $LASTEXITCODE
    $sw.Stop()
    if ($rc -ne 0) { exit $rc }

    if ($StampIcon) {
        $ico = Resolve-Path (Join-Path $Root "assets\logo\logo.ico")
        Stamp-PeIconFromIco -ExePath $OutPath -IcoPath $ico.Path
        Write-Host "Stamped Explorer icon resource #1 from $($ico.Path)"
    }

    $sz = (Get-Item $OutPath).Length
    Write-Host ("Built {0}: {1:N0} bytes ({2:N1} KB / {3:N3} MB SI) in {4} ms" -f $OutPath, $sz, ($sz / 1024.0), ($sz / 1e6), $sw.ElapsedMilliseconds)
    $ortPath = Join-Path (Split-Path -Parent $OutPath) "onnxruntime.dll"
    if (Test-Path $ortPath) {
        $ortSz = (Get-Item $ortPath).Length
        $tot = $sz + $ortSz
        Write-Host ("Runtime bundle (exe + onnxruntime.dll): {0:N0} bytes ({1:N3} MB SI / {2:N2} MiB)" -f $tot, ($tot / 1e6), ($tot / 1048576.0))
    }
} finally {
    Pop-Location
}
