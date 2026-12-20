# Halo 3: ODST auto-updater called by Halo3ODST.exe before launch.
# Exit 0 to continue launching, or 10 to relaunch after a successful update.
param(
    [Parameter(Mandatory = $true)]
    [string]$InstallDir,

    [string]$CurrentVersion = "unknown",
    [string]$Repo = "summers-aaron/halo-3-odst",
    [string]$TargetVersion = "",
    [string]$PinnedVersionFile = "",
    [switch]$ListVersions,
    [switch]$IncludePrereleases,
    [switch]$Force
)

if ($env:RECOMPLAUNCHER -eq '1') { exit 0 }

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

function Parse-Version([string]$Text) {
    if (-not $Text) { return $null }
    $s = $Text.Trim()
    if ($s -match '-dirty\z') { $s = $s.Substring(0, $s.Length - 6) }
    $Dist = [int64]0
    $GitMatch = [regex]::Match($s, '-([0-9]+)-g[0-9a-fA-F]+\z')
    if ($GitMatch.Success) {
        $Dist = [int64]$GitMatch.Groups[1].Value
        $s = $s.Substring(0, $GitMatch.Index)
    }
    $Match = [regex]::Match($s, '^v?([0-9]+)\.([0-9]+)\.([0-9]+)(?:\.([0-9]+))?(?:-([0-9A-Za-z][0-9A-Za-z.-]*))?\z')
    if (-not $Match.Success) { return $null }
    $Pre = if ($Match.Groups[5].Success) { $Match.Groups[5].Value } else { "" }
    $Tokens = [Collections.Generic.List[object]]::new()
    if ($Pre.Length -gt 0) {
        foreach ($Part in ($Pre -split '\.')) {
            if ($Part -match '^[0-9]+\z') {
                $Tokens.Add(@($true, [int64]$Part))
            } else {
                $Sub = [regex]::Match($Part, '^([A-Za-z-]+)([0-9]+)\z')
                if ($Sub.Success) {
                    $Tokens.Add(@($false, $Sub.Groups[1].Value.ToLowerInvariant()))
                    $Tokens.Add(@($true, [int64]$Sub.Groups[2].Value))
                } else {
                    $Tokens.Add(@($false, $Part.ToLowerInvariant()))
                }
            }
        }
    }
    return @{
        Major    = [int64]$Match.Groups[1].Value
        Minor    = [int64]$Match.Groups[2].Value
        Patch    = [int64]$Match.Groups[3].Value
        Hotfix   = if ($Match.Groups[4].Success) { [int64]$Match.Groups[4].Value } else { [int64]0 }
        IsStable = ($Pre.Length -eq 0)
        Tokens   = $Tokens
        Dist     = $Dist
    }
}

function Compare-Version($A, $B) {
    foreach ($Key in @('Major', 'Minor', 'Patch', 'Hotfix')) {
        if ($A[$Key] -lt $B[$Key]) { return -1 }
        if ($A[$Key] -gt $B[$Key]) { return 1 }
    }
    if ($A.IsStable -ne $B.IsStable) { return $(if ($A.IsStable) { 1 } else { -1 }) }
    $Count = [Math]::Min($A.Tokens.Count, $B.Tokens.Count)
    for ($i = 0; $i -lt $Count; $i++) {
        $ta = $A.Tokens[$i]
        $tb = $B.Tokens[$i]
        if ($ta[0] -and $tb[0]) {
            if ($ta[1] -lt $tb[1]) { return -1 }
            if ($ta[1] -gt $tb[1]) { return 1 }
        } elseif ($ta[0] -ne $tb[0]) {
            return $(if ($ta[0]) { -1 } else { 1 })
        } else {
            $c = [string]::CompareOrdinal($ta[1], $tb[1])
            if ($c -lt 0) { return -1 }
            if ($c -gt 0) { return 1 }
        }
    }
    if ($A.Tokens.Count -lt $B.Tokens.Count) { return -1 }
    if ($A.Tokens.Count -gt $B.Tokens.Count) { return 1 }
    if ($A.Dist -lt $B.Dist) { return -1 }
    if ($A.Dist -gt $B.Dist) { return 1 }
    return 0
}

function Normalize-Tag([string]$Text) {
    if (-not $Text) { return "" }
    $t = $Text.Trim()
    if ($t.StartsWith("v") -or $t.StartsWith("V")) { $t = $t.Substring(1) }
    return $t
}

if ($env:ODST_UPDATE_REPO) { $Repo = $env:ODST_UPDATE_REPO }
$ApiBase = if ($env:ODST_UPDATE_API_BASE) {
    $env:ODST_UPDATE_API_BASE.TrimEnd('/')
} else {
    "https://api.github.com/repos/$Repo"
}

if ($ListVersions) {
    $ListUrl = "$ApiBase/releases?per_page=20"
    $ListUri = $null
    if (-not [uri]::TryCreate($ListUrl, [UriKind]::Absolute, [ref]$ListUri) -or
        ($ListUri.Scheme -ne 'https' -and $ListUri.Scheme -ne 'http')) {
        exit 1
    }
    $Token = $null
    if ($ListUri.Scheme -eq 'https' -and $ListUri.Host -eq 'api.github.com' -and $ListUri.IsDefaultPort) {
        $Token = if ($env:ODST_UPDATE_TOKEN) { $env:ODST_UPDATE_TOKEN } elseif ($env:ODST_GITHUB_TOKEN) { $env:ODST_GITHUB_TOKEN } else { $env:GITHUB_TOKEN }
    }
    $IsInstallerInstall = Test-Path -LiteralPath (Join-Path $InstallDir "Uninstall.exe") -PathType Leaf
    $Client = $null
    $Response = $null
    try {
        [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
        Add-Type -AssemblyName System.Net.Http
        $Client = [Net.Http.HttpClient]::new()
        $Client.MaxResponseContentBufferSize = 2097152
        $Client.DefaultRequestHeaders.UserAgent.ParseAdd('halo3-odst-pc-updater')
        $Client.DefaultRequestHeaders.Accept.ParseAdd('application/vnd.github+json')
        if ($Token) {
            $Client.DefaultRequestHeaders.Authorization = [Net.Http.Headers.AuthenticationHeaderValue]::new('Bearer', $Token)
        }
        $Request = $Client.GetAsync($ListUri)
        if (-not $Request.Wait(4000)) { exit 1 }
        $Response = $Request.Result
        if (-not $Response.IsSuccessStatusCode) { exit 1 }
        $Releases = $Response.Content.ReadAsStringAsync().GetAwaiter().GetResult() | ConvertFrom-Json
        foreach ($Rel in $Releases) {
            if ($Rel.draft -or -not $Rel.tag_name) { continue }
            $Names = @($Rel.assets | ForEach-Object { $_.name })
            $HasAsset = $false
            if ($IsInstallerInstall -and ($Names -ccontains "Halo3ODST-Setup.exe") -and ($Names -ccontains "Halo3ODST-Setup.exe.sha256")) {
                $HasAsset = $true
            } elseif (($Names -ccontains "Halo3ODST-Windows-Portable.zip") -and ($Names -ccontains "Halo3ODST-Windows-Portable.zip.sha256")) {
                $HasAsset = $true
            }
            if ($HasAsset) {
                if ($Rel.prerelease) { Write-Output "$($Rel.tag_name)`tpre" }
                else { Write-Output $Rel.tag_name }
            }
        }
        exit 0
    } catch {
        exit 1
    } finally {
        if ($Response) { $Response.Dispose() }
        if ($Client) { $Client.Dispose() }
    }
}

$IncludePre = $IncludePrereleases.IsPresent -or ($env:ODST_INCLUDE_PRERELEASES -eq '1')
$DesiredTag = $TargetVersion.Trim()
$ExplicitSwitch = $DesiredTag.Length -gt 0
if ($DesiredTag -ieq "latest" -or $DesiredTag -ieq "auto") {
    $DesiredTag = ""
    $IncludePre = $false
} elseif ($DesiredTag -ieq "prerelease" -or $DesiredTag -ieq "pre") {
    $DesiredTag = ""
    $IncludePre = $true
}

if (-not $ExplicitSwitch -and $PinnedVersionFile -and (Test-Path -LiteralPath $PinnedVersionFile -PathType Leaf)) {
    try {
        $Pinned = (Get-Content -LiteralPath $PinnedVersionFile -Raw).Trim()
        if ($Pinned -ieq "prerelease" -or $Pinned -ieq "pre") {
            $IncludePre = $true
        } elseif ($Pinned -and ($Pinned -ine "latest") -and ($Pinned -ine "auto")) {
            if ((Normalize-Tag $Pinned) -ceq (Normalize-Tag $CurrentVersion)) {
                exit 0
            }
            $DesiredTag = $Pinned
        }
    } catch { }
}

$AllowAnyDirection = ($DesiredTag.Length -gt 0 -or $ExplicitSwitch)
$LocalVersion = Parse-Version $CurrentVersion
if (-not $AllowAnyDirection -and $null -eq $LocalVersion) { exit 0 }

$ApiUrl = if ($DesiredTag.Length -gt 0) {
    if ($DesiredTag -notmatch '^[A-Za-z0-9._-]+$') { exit 1 }
    "$ApiBase/releases/tags/$DesiredTag"
} elseif ($env:ODST_UPDATE_API_URL) {
    $env:ODST_UPDATE_API_URL
} else {
    "$ApiBase/releases?per_page=20"
}

$ApiUri = $null
if (-not [uri]::TryCreate($ApiUrl, [UriKind]::Absolute, [ref]$ApiUri) -or
    ($ApiUri.Scheme -ne 'https' -and $ApiUri.Scheme -ne 'http')) {
    exit 0
}

$Token = $null
if ($ApiUri.Scheme -eq 'https' -and $ApiUri.Host -eq 'api.github.com' -and $ApiUri.IsDefaultPort) {
    $Token = if ($env:ODST_UPDATE_TOKEN) { $env:ODST_UPDATE_TOKEN } elseif ($env:ODST_GITHUB_TOKEN) { $env:ODST_GITHUB_TOKEN } else { $env:GITHUB_TOKEN }
}

# Use an explicit wall-clock wait because Windows PowerShell's web cmdlet
# timeout can be exceeded by DNS resolution.
$Client = $null
$Response = $null
try {
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    Add-Type -AssemblyName System.Net.Http
    $Client = [Net.Http.HttpClient]::new()
    $Client.MaxResponseContentBufferSize = 2097152
    $Client.DefaultRequestHeaders.UserAgent.ParseAdd('halo3-odst-pc-updater')
    $Client.DefaultRequestHeaders.Accept.ParseAdd('application/vnd.github+json')
    if ($Token) {
        $Client.DefaultRequestHeaders.Authorization = [Net.Http.Headers.AuthenticationHeaderValue]::new('Bearer', $Token)
    }

    $Request = $Client.GetAsync($ApiUri)
    if (-not $Request.Wait(5000)) { exit 0 }
    $Response = $Request.Result
    if (-not $Response.IsSuccessStatusCode) { exit 0 }
    $ParsedJson = $Response.Content.ReadAsStringAsync().GetAwaiter().GetResult() | ConvertFrom-Json
} catch {
    exit 0
} finally {
    if ($Response) { $Response.Dispose() }
    if ($Client) { $Client.Dispose() }
}

$IsInstallerInstall = Test-Path -LiteralPath (Join-Path $InstallDir "Uninstall.exe") -PathType Leaf
$IsList = $ParsedJson -is [System.Array]
$Candidates = if ($IsList) { $ParsedJson } else { @($ParsedJson) }

$Release = $null
$Package = $null
$Checksum = $null
foreach ($Cand in $Candidates) {
    if (-not $Cand) { continue }
    if ($IsList -and ($Cand.draft -or (-not $IncludePre -and $Cand.prerelease))) { continue }
    $CandPkg = $null
    if ($IsInstallerInstall) {
        $CandPkg = $Cand.assets | Where-Object { $_.name -ceq "Halo3ODST-Setup.exe" } | Select-Object -First 1
    }
    if (-not $CandPkg) { $CandPkg = $Cand.assets | Where-Object { $_.name -ceq "Halo3ODST-Windows-Portable.zip" } | Select-Object -First 1 }
    if (-not $CandPkg) { continue }
    $CandSha = $Cand.assets | Where-Object { $_.name -ceq "$($CandPkg.name).sha256" } | Select-Object -First 1
    if (-not $CandSha) { continue }
    $Release = $Cand
    $Package = $CandPkg
    $Checksum = $CandSha
    break
}
if (-not $Release -or -not $Package -or -not $Checksum) { exit 0 }

$LatestVersion = Parse-Version $Release.tag_name
if (-not $AllowAnyDirection) {
    if ($null -eq $LatestVersion) { exit 0 }
    $Cmp = Compare-Version $LatestVersion $LocalVersion
    if ($Cmp -le 0) {
        if ($Force -and $Cmp -eq 0) {
            Write-Host "halo3-odst: already up to date ($CurrentVersion)"
        }
        exit 0
    }
} elseif ((Normalize-Tag $Release.tag_name) -ceq (Normalize-Tag $CurrentVersion)) {
    exit 0
}

$IsInstaller = $Package.name -ceq "Halo3ODST-Setup.exe"

function Save-ReleaseAsset($Asset, [string]$Destination, [int]$Timeout) {
    $Headers = @{ "User-Agent" = "halo3-odst-pc-updater"; "Accept" = "application/octet-stream" }
    $Url = $Asset.browser_download_url
    if ($Token) {
        $Url = $Asset.url
        $Headers["Authorization"] = "Bearer $Token"
    }
    $Uri = $null
    if (-not [uri]::TryCreate($Url, [UriKind]::Absolute, [ref]$Uri) -or
        ($Uri.Scheme -ne 'https' -and ($Uri.Scheme -ne 'http' -or $ApiUri.Scheme -ne 'http')) -or
        ($Token -and ($Uri.Host -ne 'api.github.com' -or -not $Uri.IsDefaultPort))) {
        throw "Invalid release asset URL"
    }
    Invoke-WebRequest -UseBasicParsing -Uri $Uri -Headers $Headers -OutFile $Destination -TimeoutSec $Timeout
}

$Lock = $null
$TempDir = $null
$Backups = [ordered]@{}
$Targets = [Collections.Generic.List[string]]::new()
$RestoreFailed = $false
$VersionPath = Join-Path $InstallDir "VERSION"

try {
    # The install directory also keeps staged moves on the same volume.
    $LockPath = Join-Path $InstallDir ".halo3-odst-update.lock"
    try {
        $Lock = [IO.FileStream]::new($LockPath, [IO.FileMode]::OpenOrCreate, [IO.FileAccess]::ReadWrite,
            [IO.FileShare]::None, 1, [IO.FileOptions]::DeleteOnClose)
    } catch {
        exit 0
    }

    $InstalledText = (Get-Content -LiteralPath $VersionPath -Raw).Trim()
    if (-not $AllowAnyDirection) {
        $InstalledVersion = Parse-Version $InstalledText
        if ($null -eq $InstalledVersion -or (Compare-Version $LatestVersion $InstalledVersion) -le 0) { exit 0 }
    } elseif ((Normalize-Tag $Release.tag_name) -ceq (Normalize-Tag $InstalledText)) {
        exit 0
    }

    $TempDir = Join-Path $InstallDir (".halo3-odst-update-" + [guid]::NewGuid().ToString("N"))
    [IO.Directory]::CreateDirectory($TempDir) | Out-Null
    $ShaPath = Join-Path $TempDir $Checksum.name
    Save-ReleaseAsset $Checksum $ShaPath 5
    if ((Get-Item -LiteralPath $ShaPath).Length -gt 4096) { exit 0 }
    $Digest = [regex]::Match((Get-Content -LiteralPath $ShaPath -Raw).Trim(), '\A([0-9a-fA-F]{64})(?:[ \t]+[^\r\n]*)?\z')
    if (-not $Digest.Success) { exit 0 }

    $PackagePath = Join-Path $TempDir $Package.name
    Save-ReleaseAsset $Package $PackagePath 120
    $Actual = (Get-FileHash -LiteralPath $PackagePath -Algorithm SHA256).Hash
    if ($Actual -ne $Digest.Groups[1].Value) { exit 0 }

    $Stage = Join-Path $TempDir "stage"
    $BackupDir = Join-Path $TempDir "backup"
    [IO.Directory]::CreateDirectory($Stage) | Out-Null
    [IO.Directory]::CreateDirectory($BackupDir) | Out-Null
    if ($IsInstaller) {
        $Names = @("Halo3ODST.exe", "bin", "SHADER_ABI", "BUILD_MANIFEST.txt", "recomplauncher.json", "Uninstall.exe", "VERSION")
        $BinDir = Join-Path $InstallDir "bin"
        if (Test-Path -LiteralPath $BinDir -PathType Container) {
            Copy-Item -LiteralPath $BinDir -Destination $Stage -Recurse -Force
        }
    } else {
        $ExtractDir = Join-Path $TempDir "extracted"
        Expand-Archive -LiteralPath $PackagePath -DestinationPath $ExtractDir
        $SourceRoot = $ExtractDir
        $WrappedRoot = Join-Path $ExtractDir "Halo3ODST-Windows-Portable"
        if (Test-Path -LiteralPath $WrappedRoot -PathType Container) {
            $SourceRoot = $WrappedRoot
        }
        if (-not (Test-Path -LiteralPath (Join-Path $SourceRoot "Halo3ODST.exe") -PathType Leaf) -or
            -not (Test-Path -LiteralPath (Join-Path $SourceRoot "bin/halo3-odst.exe") -PathType Leaf)) {
            exit 0
        }
        $PackageVersionRaw = (Get-Content -LiteralPath (Join-Path $SourceRoot "VERSION") -Raw).Trim()
        $PackageVersion = Parse-Version $PackageVersionRaw
        if ($AllowAnyDirection) {
            if ((Normalize-Tag $PackageVersionRaw) -cne (Normalize-Tag $Release.tag_name) -and
                ($null -eq $PackageVersion -or $null -eq $LatestVersion -or (Compare-Version $PackageVersion $LatestVersion) -ne 0)) {
                exit 0
            }
        } else {
            if ($null -eq $PackageVersion -or $null -eq $LatestVersion -or (Compare-Version $PackageVersion $LatestVersion) -lt 0) {
                exit 0
            }
        }

        $Entries = Get-ChildItem -LiteralPath $SourceRoot | Sort-Object { $_.Name -eq "VERSION" }
        $Names = @($Entries.Name)
        foreach ($Entry in $Entries) {
            $Existing = Join-Path $InstallDir $Entry.Name
            if ($Entry.PSIsContainer -and (Test-Path -LiteralPath $Existing -PathType Container)) {
                Copy-Item -LiteralPath $Existing -Destination $Stage -Recurse -Force
            }
            Copy-Item -LiteralPath $Entry.FullName -Destination $Stage -Recurse -Force
        }
    }

    # Rename the running launcher and back up the other package paths before
    # publishing anything. Keep the old launcher until Windows releases it.
    $OldLauncher = Join-Path $InstallDir "Halo3ODST.exe.old"
    if (Test-Path -LiteralPath $OldLauncher -PathType Leaf) { Remove-Item -LiteralPath $OldLauncher -Force }
    foreach ($Name in $Names) {
        $Path = Join-Path $InstallDir $Name
        if (Test-Path -LiteralPath $Path) {
            $Backup = if ($Name -eq "Halo3ODST.exe") { $OldLauncher } else { Join-Path $BackupDir $Name }
            Move-Item -LiteralPath $Path -Destination $Backup
            $Backups[$Path] = $Backup
        }
        $Targets.Add($Path)
    }

    foreach ($Entry in (Get-ChildItem -LiteralPath $Stage | Sort-Object { $_.Name -eq "VERSION" })) {
        Move-Item -LiteralPath $Entry.FullName -Destination $InstallDir
    }
    if ($IsInstaller) {
        # NSIS requires /D to be the last argument and its path to be unquoted.
        $Setup = Start-Process -FilePath $PackagePath -ArgumentList "/S /D=$InstallDir" -Wait -PassThru
        $InstalledVersionRaw = (Get-Content -LiteralPath $VersionPath -Raw).Trim()
        $InstalledVersion = Parse-Version $InstalledVersionRaw
        $VersionOk = if ($AllowAnyDirection) {
            ((Normalize-Tag $InstalledVersionRaw) -ceq (Normalize-Tag $Release.tag_name)) -or
            ($null -ne $InstalledVersion -and $null -ne $LatestVersion -and (Compare-Version $InstalledVersion $LatestVersion) -eq 0)
        } else {
            $null -ne $InstalledVersion -and $null -ne $LatestVersion -and (Compare-Version $InstalledVersion $LatestVersion) -ge 0
        }
        if ($Setup.ExitCode -ne 0 -or -not $VersionOk -or
            -not (Test-Path -LiteralPath (Join-Path $InstallDir "Halo3ODST.exe") -PathType Leaf) -or
            -not (Test-Path -LiteralPath (Join-Path $InstallDir "bin/halo3-odst.exe") -PathType Leaf)) {
            throw "Installer did not complete the update"
        }
    }
    Write-Host "==> Updated to $($Release.tag_name)!"
    exit 10
} catch {
    foreach ($Path in $Targets) {
        try {
            if (Test-Path -LiteralPath $Path) { Remove-Item -LiteralPath $Path -Recurse -Force }
            if ($Backups.Contains($Path)) { Move-Item -LiteralPath $Backups[$Path] -Destination $Path }
        } catch {
            $RestoreFailed = $true
        }
    }
    if ($RestoreFailed) {
        Write-Warning "halo3-odst: could not restore all update files. Backups remain in '$TempDir'."
    } elseif ($Force) {
        Write-Host "halo3-odst: update failed ($($_.Exception.Message))"
    }
    exit 0
} finally {
    if ($TempDir -and -not $RestoreFailed) {
        Remove-Item -LiteralPath $TempDir -Recurse -Force -ErrorAction SilentlyContinue
    }
    if ($Lock) { $Lock.Dispose() }
}
