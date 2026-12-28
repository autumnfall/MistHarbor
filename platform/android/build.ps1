[CmdletBinding()]
param(
    [string]$Sdk = $env:ANDROID_HOME,
    [string]$JavaHome = $env:JAVA_HOME,
    [string]$Tools = '36.1.0',
    [string]$Distro = 'Ubuntu-24.04',
    [string]$ArtNode = 'node.exe',
    [string]$OutputDir = 'exports',
    [switch]$PackageOnly
)
$ErrorActionPreference='Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$Sdk) {throw 'Set ANDROID_HOME or use -Sdk.'}
if (!$JavaHome) {throw 'Set JAVA_HOME or use -JavaHome.'}
$bin = Join-Path $JavaHome 'bin'
$bt = Join-Path $Sdk "build-tools\$Tools"
$platform = Join-Path $Sdk 'platforms\android-36\android.jar'
$work = Join-Path $root 'build\android'
$keyDir = Join-Path $root '.signing'
$apk = Join-Path (Join-Path $root $OutputDir) 'MistHarbor.apk'
function Invoke-BuildStep {
    param([string]$Executable,[Parameter(ValueFromRemainingArguments=$true)][string[]]$Arguments)
    & $Executable @Arguments
    if ($LASTEXITCODE -ne 0) {throw "Build step failed ($LASTEXITCODE)  $Executable"}
}
Push-Location $root
try {
    if (!$PackageOnly) {
        Invoke-BuildStep 'wsl.exe' '-d' $Distro '--cd' $root '--exec' 'make' '-j3' 'android-libs' 'frames' "ART_NODE=$ArtNode"
    }
    foreach ($folder in @($OutputDir,'.signing','build\android\res\drawable-nodpi','build\android\classes','build\android\dex')) {
        New-Item -ItemType Directory -Force -Path $folder | Out-Null
    }
    Copy-Item -LiteralPath 'build\frames\icon.png' -Destination "$work\res\drawable-nodpi\harbor.png"
    Invoke-BuildStep "$bt\aapt2.exe" 'compile' '--dir' "$work\res" '-o' "$work\res.zip"
    Invoke-BuildStep "$bt\aapt2.exe" 'link' '-o' "$work\base.apk" '-I' $platform '--manifest' "$PSScriptRoot\AndroidManifest.xml" "$work\res.zip"
    Invoke-BuildStep "$bin\javac.exe" '-encoding' 'UTF-8' '-source' '8' '-target' '8' '-bootclasspath' $platform '-d' "$work\classes" "$PSScriptRoot\HarborActivity.java"
    Invoke-BuildStep "$bin\jar.exe" 'cf' "$work\code.jar" '-C' "$work\classes" '.'
    Invoke-BuildStep "$bin\java.exe" '-cp' "$bt\lib\d8.jar" 'com.android.tools.r8.D8' '--release' '--lib' $platform '--min-api' '24' '--output' "$work\dex" "$work\code.jar"

    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [System.IO.Compression.ZipFile]::Open("$work\base.apk",[System.IO.Compression.ZipArchiveMode]::Update)
    try {
        # ZIP entries need forward slashes even when packaging on Windows.
        $licenses = Join-Path $root 'licenses'
        foreach ($file in (Get-ChildItem -LiteralPath $licenses -File -Recurse -Filter '*.txt' | Sort-Object FullName)) {
            $entry = 'assets/' + $file.FullName.Substring($licenses.Length + 1).Replace('\','/')
            [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,$file.FullName,$entry) | Out-Null
        }
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,"$work\dex\classes.dex","classes.dex") | Out-Null
        foreach($abi in @('arm64-v8a','armeabi-v7a','x86_64')) {
            $entry = "lib/$abi/libmistharbor.so"
            [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,"$work/$entry",$entry) | Out-Null
        }
    } finally { $archive.Dispose() }
    Invoke-BuildStep "$bt\zipalign.exe" '-f' '-P' '16' '4' "$work\base.apk" "$work\aligned.apk"

    # Per-project development key. Never expose a password via command arguments.
    $store = "$keyDir\mist-harbor.p12"
    $password = "$keyDir\local.pass"
    if (!(Test-Path -LiteralPath $store)) {
        if (!(Test-Path -LiteralPath $password)) {
            $bytes = New-Object byte[] 32
            $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
            try { $rng.GetBytes($bytes) } finally { $rng.Dispose() }
            [IO.File]::WriteAllText($password,[Convert]::ToBase64String($bytes),[Text.Encoding]::ASCII)
        }
        Invoke-BuildStep "$bin\keytool.exe" '-genkeypair' '-alias' 'mistharbor-dev' '-storetype' 'PKCS12' '-keystore' $store '-storepass:file' $password '-keypass:file' $password '-keyalg' 'RSA' '-keysize' '3072' '-validity' '10000' '-dname' 'CN=Mist Harbor Local Development'
    }
    Invoke-BuildStep "$bin\java.exe" '-jar' "$bt\lib\apksigner.jar" 'sign' '--ks' $store '--ks-pass' "file:$password" '--v4-signing-enabled' 'false' '--out' $apk "$work\aligned.apk"
    Invoke-BuildStep "$bin\java.exe" '-jar' "$bt\lib\apksigner.jar" 'verify' '--verbose' $apk
    Invoke-BuildStep "$bt\zipalign.exe" '-c' '-P' '16' '4' $apk
    Invoke-BuildStep "$bt\aapt2.exe" 'dump' 'badging' $apk
} finally { Pop-Location }
