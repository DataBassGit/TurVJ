<#
.SYNOPSIS
  TurVJ clip converter: any video -> HAP (.mov) + 160x90 JPEG thumbnail.

.DESCRIPTION
  Converts video files (or all videos in folders) to the HAP codec the TurVJ
  handheld plays, scaled/padded to an exact 16:9 size, without audio.
  Requires ffmpeg + ffprobe (PATH, F:\ffmpeg\bin or next to this script).

.EXAMPLE
  .\turvj-convert.ps1 "D:\footage" -Size 720
  .\turvj-convert.ps1 clip1.mp4 clip2.mov -OutDir E:\out -Fps 0
#>
[CmdletBinding()]
param(
    # Files and/or folders (all remaining positional arguments).
    [Parameter(Position = 0, ValueFromRemainingArguments = $true)]
    [string[]]$Path,
    [string]$OutDir,
    [ValidateSet(360, 540, 720)][int]$Size = 540,
    [ValidateRange(0, 240)][double]$Fps = 0,
    [ValidateSet('hap', 'hap_alpha', 'hap_q')][string]$Format = 'hap',
    [ValidateRange(1, 64)][int]$Chunks = 1,
    [switch]$Recurse,
    # Cut away black bars baked into the picture (letterbox / pillarbox), where they are plainly bars.
    [switch]$Crop,
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
$inv = [System.Globalization.CultureInfo]::InvariantCulture
$VideoExt = @('.mov', '.mp4', '.mkv', '.avi', '.m4v', '.mxf', '.webm', '.mpg', '.wmv')
$WarnMBps = 8.0   # SD card reads ~20 MB/s; above this a clip may only work alone

# Make Czech text readable in the console (the .bat also does chcp 65001).
try { [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false) } catch { }

function Say([string]$Text, [string]$Color) {
    if ($Color) { Write-Host $Text -ForegroundColor $Color } else { Write-Host $Text }
}

# ---------------------------------------------------------------- tools ----
function Find-Tool([string]$Name) {
    $cmd = Get-Command $Name -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd) { return $cmd.Source }
    foreach ($dir in @('F:\ffmpeg\bin', $PSScriptRoot)) {
        if (-not $dir) { continue }
        $p = Join-Path $dir ($Name + '.exe')
        if (Test-Path -LiteralPath $p) { return $p }
    }
    return $null
}

$ffmpeg = Find-Tool 'ffmpeg'
$ffprobe = Find-Tool 'ffprobe'
if (-not $ffmpeg -or -not $ffprobe) {
    Say 'ERROR: ffmpeg or ffprobe was not found.' 'Red'
    Say '  Install ffmpeg and add its "bin" folder to PATH,' 'Red'
    Say '  or copy it to F:\ffmpeg\bin or next to this script.' 'Red'
    exit 1
}

# Quote one argument for a Windows command line.
function Quote-Arg([string]$a) {
    if ($a -eq '') { return '""' }
    if ($a -notmatch '[\s"]') { return $a }
    $s = $a -replace '(\\*)"', '$1$1\"'
    $s = $s -replace '(\\+)$', '$1$1'
    return '"' + $s + '"'
}

# Run a native tool, capture stdout/stderr (no PowerShell stderr quirks).
function Invoke-Tool([string]$Exe, [string[]]$ToolArgs) {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $Exe
    $psi.Arguments = (($ToolArgs | ForEach-Object { Quote-Arg $_ }) -join ' ')
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.StandardOutputEncoding = [System.Text.Encoding]::UTF8
    $psi.StandardErrorEncoding = [System.Text.Encoding]::UTF8
    $p = [System.Diagnostics.Process]::Start($psi)
    $errTask = $p.StandardError.ReadToEndAsync()
    $out = $p.StandardOutput.ReadToEnd()
    $p.WaitForExit()
    return [pscustomobject]@{ ExitCode = $p.ExitCode; Out = $out; Err = $errTask.Result }
}

function Get-ClipInfo([string]$File) {
    $r = Invoke-Tool $ffprobe @('-v', 'error', '-select_streams', 'v:0',
        '-show_entries', 'stream=codec_name,width,height,avg_frame_rate,r_frame_rate,color_space:format=duration',
        '-of', 'json', $File)
    if ($r.ExitCode -ne 0) { return $null }
    try { $j = $r.Out | ConvertFrom-Json } catch { return $null }
    if (-not $j.streams -or @($j.streams).Count -lt 1) { return $null }
    $s = @($j.streams)[0]
    $dur = 0.0
    if ($j.format -and $j.format.duration) {
        [void][double]::TryParse([string]$j.format.duration, [System.Globalization.NumberStyles]::Float, $inv, [ref]$dur)
    }
    $fps = 0.0
    $rate = [string]$s.avg_frame_rate
    if (-not $rate -or $rate -eq '0/0') { $rate = [string]$s.r_frame_rate }
    if ($rate -match '^(\d+)/(\d+)$' -and [double]$Matches[2] -ne 0) { $fps = [double]$Matches[1] / [double]$Matches[2] }
    return [pscustomobject]@{ Codec = $s.codec_name; Width = [int]$s.width; Height = [int]$s.height; Duration = $dur; Fps = $fps; ColorSpace = [string]$s.color_space }
}

# -Crop: black bars baked into the picture (letterbox / pillarbox). The picture is sampled at nine places; bars
# are cut only if they are plainly bars: black on one axis only, about the same on both sides, at every sample.
# A picture that is smaller on both axes (a figure on a black background) is left alone.
function Get-BarCrop([string]$File, $Info, [string]$Pre) {
    $W = $Info.Width; $H = $Info.Height
    $x0 = $W; $y0 = $H; $x1 = 0; $y1 = 0; $hits = 0
    $points = @(0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9)
    if ($Info.Duration -le 0) { $points = @(0.0) }
    foreach ($p in $points) {
        $t = $Info.Duration * $p
        $r = Invoke-Tool $ffmpeg @('-nostdin', '-hide_banner', '-loglevel', 'info', '-ss', $t.ToString('0.###', $inv),
            '-i', $File, '-map', '0:v:0', '-an', '-frames:v', '2',
            '-vf', ($Pre + 'cropdetect=limit=24:round=2:reset=0'), '-f', 'null', '-')
        $m = [regex]::Matches($r.Err, 'crop=(\d+):(\d+):(\d+):(\d+)')
        if ($m.Count -lt 1) { continue }   # a black frame gives no usable box
        $g = $m[$m.Count - 1].Groups
        $cw = [int]$g[1].Value; $ch = [int]$g[2].Value; $cx = [int]$g[3].Value; $cy = [int]$g[4].Value
        if ($cw -lt 16 -or $ch -lt 16) { continue }
        $x0 = [Math]::Min($x0, $cx); $y0 = [Math]::Min($y0, $cy)
        $x1 = [Math]::Max($x1, $cx + $cw); $y1 = [Math]::Max($y1, $cy + $ch)
        $hits++
    }
    if ($hits -lt [Math]::Min(3, $points.Count)) { return $null }
    $tolW = [Math]::Max(4, [int]($W * 0.01)); $tolH = [Math]::Max(4, [int]($H * 0.01))
    $left = $x0; $right = $W - $x1; $top = $y0; $bottom = $H - $y1
    $fullW = ($left -le $tolW) -and ($right -le $tolW)
    $fullH = ($top -le $tolH) -and ($bottom -le $tolH)
    if ($fullW -and -not $fullH -and ($top + $bottom) -ge ($H * 0.04) -and [Math]::Abs($top - $bottom) -le [Math]::Max(8, $H * 0.05)) {
        $cy = $top - ($top % 2); $ch = $y1 - $cy; $ch = $ch - ($ch % 2)
        return [pscustomobject]@{ Filter = ('crop={0}:{1}:0:{2},' -f $W, $ch, $cy); What = 'bars at the top and bottom removed'; W = $W; H = $ch }
    }
    if ($fullH -and -not $fullW -and ($left + $right) -ge ($W * 0.04) -and [Math]::Abs($left - $right) -le [Math]::Max(8, $W * 0.05)) {
        $cx = $left - ($left % 2); $cw = $x1 - $cx; $cw = $cw - ($cw % 2)
        return [pscustomobject]@{ Filter = ('crop={0}:{1}:{2}:0,' -f $cw, $H, $cx); What = 'bars on the left and right removed'; W = $cw; H = $H }
    }
    return $null
}

# ------------------------------------------------------------- inputs -----
$cwd = (Get-Location).ProviderPath
if (-not $Path -or @($Path).Count -eq 0) {
    $ans = Read-Host 'Enter (or drag here) a folder or a video file'
    $Path = @($ans)
}
# Strip stray quotes (e.g. from a trailing backslash before a closing quote).
$Path = @($Path | ForEach-Object { ([string]$_).Trim().Trim('"').Trim() } | Where-Object { $_ })
if ($Path.Count -eq 0) { Say 'No path was given.' 'Red'; exit 1 }

$resolved = @()
foreach ($p in $Path) {
    if (Test-Path -LiteralPath $p) { $resolved += (Resolve-Path -LiteralPath $p).ProviderPath }
    else { Say ('Not found, skipping: ' + $p) 'Yellow' }
}
if ($resolved.Count -eq 0) { Say 'No valid path.' 'Red'; exit 1 }

# Default output folder: "TurVJ" next to the first input (inside it if it is a folder).
if (-not $OutDir) {
    $first = $resolved[0]
    if (Test-Path -LiteralPath $first -PathType Container) { $base = $first }
    else { $base = [System.IO.Path]::GetDirectoryName($first) }   # Split-Path -LiteralPath has no -Parent in PowerShell 5.1
    $OutDir = Join-Path $base 'TurVJ'
}
elseif (-not [System.IO.Path]::IsPathRooted($OutDir)) {
    $OutDir = Join-Path $cwd $OutDir
}
$OutDir = [System.IO.Path]::GetFullPath($OutDir).TrimEnd('\')

# Collect video files; never pick up files that already live in the output folder.
$files = New-Object System.Collections.ArrayList
$seen = @{}
foreach ($p in $resolved) {
    if (Test-Path -LiteralPath $p -PathType Container) {
        $gci = @{ LiteralPath = $p; File = $true }
        if ($Recurse) { $gci['Recurse'] = $true }
        $items = Get-ChildItem @gci | Where-Object { $VideoExt -contains $_.Extension.ToLowerInvariant() }
    }
    else {
        $items = @(Get-Item -LiteralPath $p)   # explicitly named file: accept any extension
    }
    foreach ($f in $items) {
        $dir = $f.DirectoryName.TrimEnd('\')
        if ($dir -ieq $OutDir -or $dir.StartsWith($OutDir + '\', [System.StringComparison]::OrdinalIgnoreCase)) { continue }
        $k = $f.FullName.ToLowerInvariant()
        if (-not $seen.ContainsKey($k)) { $seen[$k] = $true; [void]$files.Add($f) }
    }
}
if ($files.Count -eq 0) { Say 'No videos found (mov, mp4, mkv, avi, m4v, mxf, webm, mpg, wmv).' 'Yellow'; exit 1 }

# ----------------------------------------------------------- settings -----
$W = [int]($Size * 16 / 9)
$H = $Size
$fpsLabel = 'source fps'
$fpsFilter = ''
if ($Fps -gt 0) {
    $fpsLabel = ($Fps.ToString('0.###', $inv)) + ' fps'
    $fpsFilter = ',fps=' + $Fps.ToString('0.###', $inv)
}
$BytesPerMB = 1000000.0

Say ''
Say ('TurVJ converter: {0} files -> HAP ({1}), {2}x{3}, {4}, chunks {5}' -f $files.Count, $Format, $W, $H, $fpsLabel, $Chunks) 'Cyan'
Say ('Output folder: ' + $OutDir) 'Cyan'
Say '(1 MB = 1 000 000 B)'
if (-not (Test-Path -LiteralPath $OutDir)) { [void](New-Item -ItemType Directory -Path $OutDir) }

# Video filter: fit into WxH keeping aspect, pad with black to exact 16:9.
# hap_alpha keeps transparency: pad with transparent instead of black.
if ($Format -eq 'hap_alpha') {
    $vf = 'scale={0}:{1}:force_original_aspect_ratio=decrease:force_divisible_by=2,format=rgba,pad={0}:{1}:(ow-iw)/2:(oh-ih)/2:color=black@0,setsar=1{2}' -f $W, $H, $fpsFilter
}
else {
    $vf = 'scale={0}:{1}:force_original_aspect_ratio=decrease:force_divisible_by=2,pad={0}:{1}:(ow-iw)/2:(oh-ih)/2:color=black,setsar=1{2}' -f $W, $H, $fpsFilter
}
$thumbVf = 'scale=160:90:force_original_aspect_ratio=decrease,pad=160:90:(ow-iw)/2:(oh-ih)/2:color=black,setsar=1'

# ------------------------------------------------------------- batch ------
$converted = 0; $skipped = 0; $failed = 0
$totalBytes = 0L
$usedOut = @{}
$idx = 0

foreach ($f in $files) {
    $idx++
    Say ''
    Say ('[{0}/{1}] {2}' -f $idx, $files.Count, $f.Name) 'White'
    $partMov = $null
    try {
        # Unique output base name (two sources may share a name, e.g. a.mp4 + a.mov).
        $base = [System.IO.Path]::GetFileNameWithoutExtension($f.Name)
        $name = $base
        $n = 1
        while ($usedOut.ContainsKey($name.ToLowerInvariant())) {
            if ($n -eq 1) { $name = $base + '_' + $f.Extension.TrimStart('.').ToLowerInvariant() }
            else { $name = $base + '_' + $f.Extension.TrimStart('.').ToLowerInvariant() + $n }
            $n++
        }
        $usedOut[$name.ToLowerInvariant()] = $true
        $outMov = Join-Path $OutDir ($name + '.mov')
        $outJpg = Join-Path $OutDir ($name + '.jpg')

        if ($outMov -ieq $f.FullName) { throw 'output would overwrite the source file' }

        $info = Get-ClipInfo $f.FullName
        if (-not $info) { throw 'file has no readable video stream (ffprobe failed)' }
        # Resolume DXV in high quality decodes to YCgCo, which ffmpeg's scaler cannot read: zscale converts it first.
        $pre = ''
        if ($info.ColorSpace -eq 'ycgco') { $pre = 'zscale=matrixin=ycgco:matrix=709:rangein=full:range=limited,' }
        $srcFps = ''
        $cropF = ''
        if ($info.Fps -gt 0) { $srcFps = ', ' + $info.Fps.ToString('0.##') + ' fps' }
        Say ('  Source: {0}x{1}, {2} s, codec {3}{4}' -f $info.Width, $info.Height, $info.Duration.ToString('0.0'), $info.Codec, $srcFps)

        if ($Crop) {
            $bars = Get-BarCrop $f.FullName $info $pre
            if ($bars) { $cropF = $bars.Filter; Say ('  Crop: {0}, picture {1}x{2}' -f $bars.What, $bars.W, $bars.H) }
            else { Say '  Crop: no clear bars found, left as it is' 'DarkGray' }
        }

        $movOk = (Test-Path -LiteralPath $outMov) -and ((Get-Item -LiteralPath $outMov).LastWriteTime -gt $f.LastWriteTime)
        $jpgOk = (Test-Path -LiteralPath $outJpg) -and ((Get-Item -LiteralPath $outJpg).LastWriteTime -gt $f.LastWriteTime)

        if ($movOk -and $jpgOk -and -not $Force) {
            $sz = (Get-Item -LiteralPath $outMov).Length
            $totalBytes += $sz
            $skipped++
            Say ('  Skipped: output already exists and is newer ({0:N1} MB). Use -Force to overwrite.' -f ($sz / $BytesPerMB)) 'DarkGray'
            continue
        }

        $didWork = $false
        if ($Force -or -not $movOk) {
            # Encode to a temporary name, rename when finished OK.
            $partMov = $outMov + '.part'
            $sw = [System.Diagnostics.Stopwatch]::StartNew()
            Say ('  Converting to HAP {0}x{1} ...' -f $W, $H)
            $r = Invoke-Tool $ffmpeg @('-nostdin', '-hide_banner', '-loglevel', 'error', '-y',
                '-i', $f.FullName, '-map', '0:v:0', '-an', '-sn', '-dn', '-map_chapters', '-1',
                '-vf', ($pre + $cropF + $vf), '-c:v', 'hap', '-format', $Format, '-chunks', [string]$Chunks,
                '-f', 'mov', $partMov)
            if ($r.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $partMov)) {
                $msg = ($r.Err.Trim() -split "`r?`n" | Select-Object -Last 3) -join ' | '
                throw ('ffmpeg failed: ' + $msg)
            }
            Move-Item -LiteralPath $partMov -Destination $outMov -Force
            $partMov = $null
            $sw.Stop()

            $sz = (Get-Item -LiteralPath $outMov).Length
            $mb = $sz / $BytesPerMB
            if ($info.Duration -gt 0) {
                $rate = $mb / $info.Duration
                Say ('  Output: {0}  {1:N1} MB, data rate {2:N1} MB/s  (took {3:N1} s)' -f ($name + '.mov'), $mb, $rate, $sw.Elapsed.TotalSeconds) 'Green'
                if ($rate -gt $WarnMBps) {
                    Say ('  WARNING: {0:N1} MB/s is above {1:N0} MB/s - the clip may play only on its own, not in layers (the SD card reads about 20 MB/s). Consider a smaller -Size or a lower -Fps.' -f $rate, $WarnMBps) 'Yellow'
                }
            }
            else {
                Say ('  Output: {0}  {1:N1} MB (duration unknown, data rate cannot be computed)' -f ($name + '.mov'), $mb) 'Green'
            }
            $didWork = $true
        }
        else {
            Say '  Clip (.mov) is up to date, only the thumbnail is missing.' 'DarkGray'
        }

        # Thumbnail from the middle of the clip.
        $mid = 0.0
        if ($info.Duration -gt 0) { $mid = $info.Duration / 2 }
        $tr = Invoke-Tool $ffmpeg @('-nostdin', '-hide_banner', '-loglevel', 'error', '-y',
            '-ss', $mid.ToString('0.###', $inv), '-i', $f.FullName, '-map', '0:v:0', '-an',
            '-frames:v', '1', '-vf', ($pre + $cropF + $thumbVf), '-q:v', '3', '-update', '1', $outJpg)
        if ($tr.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $outJpg)) {
            Say ('  WARNING: could not create the .jpg thumbnail: ' + $tr.Err.Trim()) 'Yellow'
        }
        else {
            Say ('  Thumbnail: {0} (160x90)' -f ($name + '.jpg'))
        }

        $totalBytes += (Get-Item -LiteralPath $outMov).Length
        if ($didWork) { $converted++ } else { $skipped++ }
    }
    catch {
        $failed++
        Say ('  ERROR: ' + $_.Exception.Message) 'Red'
        # Remove partial output.
        if ($partMov -and (Test-Path -LiteralPath $partMov)) { Remove-Item -LiteralPath $partMov -Force -ErrorAction SilentlyContinue }
    }
}

# ------------------------------------------------------------ summary -----
Say ''
Say '==================== Summary ====================' 'Cyan'
Say ('Converted: {0}   Skipped: {1}   Failed: {2}' -f $converted, $skipped, $failed) $(if ($failed -gt 0) { 'Red' } else { 'Green' })
Say ('Total output size: {0:N1} MB' -f ($totalBytes / $BytesPerMB))
Say ('Output folder: ' + $OutDir)
Say 'On the device, copy both the .mov and the .jpg to /mnt/games/TurVJ/clips'
if ($failed -gt 0) { exit 1 }
exit 0
