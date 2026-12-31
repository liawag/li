# 中文：li Windows 一键安装脚本：仅安装到当前用户家目录，不影响系统全局目录。
# English: li Windows one-click installer: installs only into the current user's home directory, never system-wide.
[CmdletBinding()]
param(
    [string]$Version = "latest",
    [string]$InstallDir = ""
)

$ErrorActionPreference = "Stop"
$Repo = if ($env:LI_REPO) { $env:LI_REPO } else { "liawag/li" }
if ([string]::IsNullOrWhiteSpace($InstallDir)) {
    $InstallDir = Join-Path $env:USERPROFILE ".li"
}

# 中文：将 0.x.0 语义版本映射到里程碑标签 mN（0.10.0 对应 v1.0.0）。
# English: Map 0.x.0 semantic versions to milestone tags mN (0.10.0 maps to v1.0.0).
function Convert-ToTag([string]$InputVersion) {
    if ($InputVersion -match '^0\.(\d+)\.0$') {
        $minor = [int]$Matches[1]
        if ($minor -eq 10) { return "v1.0.0" }
        if ($minor -ge 1 -and $minor -le 9) { return "m$($minor - 1)" }
    }
    return $InputVersion
}

# 中文：检测 Windows 架构并映射为发行资产平台名。
# English: Detect the Windows architecture and map it to the release asset platform name.
function Get-PlatformName {
    $arch = $env:PROCESSOR_ARCHITECTURE
    try {
        $archInfo = [System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
        if ($archInfo) { $arch = $archInfo }
    } catch { }
    switch -Regex ($arch) {
        '^(AMD64|X64|x86_64)$' { return "windows-x86_64" }
        '^(ARM64|Arm64|arm64)$' { return "windows-arm64" }
        default { throw "Unsupported Windows architecture: $arch" }
    }
}

if ($Version -eq "latest") {
    if ($env:LI_LATEST_TAG) {
        $Tag = $env:LI_LATEST_TAG
    } else {
        $headers = @{ "User-Agent" = "li-installer" }
        $release = Invoke-RestMethod -Uri "https://api.github.com/repos/$Repo/releases/latest" -Headers $headers
        $Tag = [string]$release.tag_name
        if (-not $Tag) { throw "Could not resolve the latest release tag" }
    }
} else {
    $Tag = Convert-ToTag $Version
}

$Platform = Get-PlatformName
$Asset = "li-$Tag-$Platform.tar.gz"
$Base = if ($env:LI_RELEASE_BASE) { $env:LI_RELEASE_BASE } else { "https://github.com/$Repo/releases/download" }
$TempDir = Join-Path ([System.IO.Path]::GetTempPath()) ("li-install-" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $TempDir | Out-Null

try {
    # 中文：下载发行包与校验和文件。
    # English: Download the release archive and checksum file.
    Write-Host "Downloading $Asset ($Tag)..."
    $archivePath = Join-Path $TempDir $Asset
    $sumsPath = Join-Path $TempDir "SHA256SUMS"
    Invoke-WebRequest -Uri "$Base/$Tag/$Asset" -OutFile $archivePath -UseBasicParsing
    Invoke-WebRequest -Uri "$Base/$Tag/SHA256SUMS" -OutFile $sumsPath -UseBasicParsing

    # 中文：校验下载归档的 SHA-256。
    # English: Verify the SHA-256 of the downloaded archive.
    $expected = $null
    foreach ($line in Get-Content $sumsPath) {
        $parts = $line.Trim() -split '\s+', 2
        if ($parts.Count -eq 2 -and $parts[1] -eq $Asset) { $expected = $parts[0].ToLowerInvariant(); break }
    }
    if (-not $expected) { throw "$Asset is missing from SHA256SUMS" }
    $actual = (Get-FileHash -Path $archivePath -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($expected -ne $actual) { throw "SHA-256 mismatch for $Asset" }

    # 中文：解压到临时目录并安装到用户家目录下的版本目录。
    # English: Extract to a temporary directory and install into a versioned directory under the user's home.
    $extractDir = Join-Path $TempDir "extract"
    New-Item -ItemType Directory -Force -Path $extractDir | Out-Null
    & tar.exe -xzf $archivePath -C $extractDir
    if ($LASTEXITCODE -ne 0) { throw "tar extraction failed" }
    $sourceExe = Join-Path $extractDir "bin\li.exe"
    if (-not (Test-Path $sourceExe)) { throw "Archive does not contain bin\li.exe" }

    $versionDir = Join-Path $InstallDir "versions\$Tag"
    if (Test-Path $versionDir) { Remove-Item -Recurse -Force $versionDir }
    New-Item -ItemType Directory -Force -Path $versionDir | Out-Null
    Copy-Item -Path (Join-Path $extractDir "*") -Destination $versionDir -Recurse -Force

    $binDir = Join-Path $InstallDir "bin"
    New-Item -ItemType Directory -Force -Path $binDir | Out-Null
    Copy-Item -Path $sourceExe -Destination (Join-Path $binDir "li.exe") -Force

    # 中文：只把用户级 PATH 指向家目录内的 bin，不修改系统级 PATH。
    # English: Add only the user-level PATH entry pointing to bin under the home directory; never modify the system PATH.
    $userPath = [Environment]::GetEnvironmentVariable("Path", "User")
    $entries = @()
    if ($userPath) { $entries = $userPath -split ';' }
    if ($entries -notcontains $binDir) {
        $newPath = if ($userPath) { "$userPath;$binDir" } else { $binDir }
        [Environment]::SetEnvironmentVariable("Path", $newPath, "User")
        Write-Host "Added $binDir to the user PATH; open a new terminal to use it."
    }
    $env:Path = "$binDir;$env:Path"

    Write-Host "Installed li $Tag for $Platform under $versionDir"
    & (Join-Path $binDir "li.exe") --version
} finally {
    if (Test-Path $TempDir) { Remove-Item -Recurse -Force $TempDir -ErrorAction SilentlyContinue }
}
