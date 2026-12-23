# The game in eighty seconds with its own sound: eight scenes played by the bot, cut on the bar, three made at a time.
#   scripts\trailer.ps1 [-NoBuild]   -> captures\raveform2-film.mp4 (1920x864), captures\raveform2-film-small.mp4 (1280x576, for sending)
# The picture is a fast phone's: the light path at a high resolution.
param([switch]$NoBuild, [string[]]$Only = @())  # -Only c6: make just that scene again and take the others from the last run
. "$PSScriptRoot\env.ps1"
if (-not $NoBuild) { & "$PSScriptRoot\build.ps1" -Target raveform2 }
$q = '--bot steady --tier 2 --lite --msaa 1'
$bpm = @([regex]::Matches((Get-Content (Join-Path $RV_ROOT 'src\audio\songs.cpp') -Raw), 'Writer w\("[^"]+", (\d+)') | ForEach-Object { [double]$_.Groups[1].Value })
$scenes = @(  # name, record, bars, arguments
    @('c0', 1, 2, "--scene game --screen title --seed 3 $q"),
    @('c1', 1, 9, "--scene play --record 1 --phase part1 --at 30 --side A --seed 6 $q"),                                                # the climb, the count, the pour
    @('c2', 1, 4, "--scene play --record 1 --phase boss --at 16 --seed 5 --cuts harmony:2,splash:1,sidechain:1 $q"),
    @('c3', 7, 6, "--scene play --record 7 --phase part2 --at 5 --side A --seed 9 --cuts harmony:2,quills:1,rainbow $q"),
    @('c4', 8, 5, "--scene play --record 8 --phase boss --at 32 --seed 5 --cuts laser_show,hi-hats:2,blot:2 $q"),
    @('c5', 3, 6, "--scene play --record 3 --phase part2 --at 26 --side A --seed 9 --cuts random:3 $q"),                                # the golden one, and what is in it
    @('c6', 6, 6, "--scene play --record 6 --phase part1 --at 46 --side A --seed 3 --cuts harmony:2,sequencer:1,sidechain:1 $q"),
    @('c7', 5, 4, "--scene play --record 5 --phase bossdead --at 0 --seed 6 --cuts random:12 $q"))
$dir = Join-Path $RV_ROOT 'captures'
$len = @{}; foreach ($c in $scenes) { $len[$c[0]] = [math]::Round($c[2] * 4 * 60 / $bpm[$c[1] - 1], 3) }
$scenes | Where-Object { -not $Only.Count -or $_[0] -in $Only } | ForEach-Object -ThrottleLimit 3 -Parallel { & "$using:PSScriptRoot\film.ps1" $_[0] -NoBuild -KeepSound -Seconds ($using:len)[$_[0]] -A $_[3] | Select-Object -Last 1 }
$in = @(); $f = ''; $i = 0; $total = 0.0
foreach ($c in $scenes) {
    $n = Join-Path $dir $c[0]
    $d = [math]::Round([int]($len[$c[0]] * 60) / 60, 4); $total += $d
    $in += @('-i', "$n.mp4", '-f', 'f32le', '-ar', '48000', '-ac', '2', '-i', "$n.f32")
    $f += "[$(2 * $i)`:v]setpts=PTS-STARTPTS[v$i];[$(2 * $i + 1)`:a]atrim=0:$d,asetpts=PTS-STARTPTS,afade=t=in:d=0.012,afade=t=out:st=$([math]::Round($d - 0.02, 3)):d=0.02[a$i];"
    $i++
}
$f += (0..($i - 1) | ForEach-Object { "[v$_][a$_]" }) -join ''
$f += "concat=n=$i`:v=1:a=1[v][a];[v]fade=t=in:d=0.3,fade=t=out:st=$($total - 1.0):d=1.0[vo];[a]volume=-1dB,afade=t=out:st=$($total - 1.2):d=1.2[ao]"
$master = Join-Path $dir 'film_master.mkv'
ffmpeg -hide_banner -loglevel error -y @in -filter_complex $f -map '[vo]' -map '[ao]' -c:v libx264 -preset fast -crf 12 -pix_fmt yuv420p -c:a pcm_f32le $master
# The large one by the graphics card where it can (AMD), the small one (under 30 MB) by the processor.
$large = Join-Path $dir 'raveform2-film.mp4'; $small = Join-Path $dir 'raveform2-film-small.mp4'
ffmpeg -hide_banner -loglevel error -y -i $master -c:v h264_amf -usage transcoding -quality quality -rc vbr_peak -b:v 12000k -maxrate 20000k -bufsize 24000k -pix_fmt yuv420p -c:a aac -b:a 192k -movflags +faststart $large 2>$null
if ($LASTEXITCODE) { ffmpeg -hide_banner -loglevel error -y -i $master -c:v libx264 -preset faster -threads 4 -crf 19 -maxrate 16000k -bufsize 24000k -pix_fmt yuv420p -c:a aac -b:a 192k -movflags +faststart $large }
ffmpeg -hide_banner -loglevel error -y -i $master -vf 'scale=1280:576:flags=lanczos' -c:v libx264 -preset faster -threads 4 -b:v 2650k -maxrate 5600k -bufsize 9000k -pix_fmt yuv420p -c:a aac -b:a 160k -movflags +faststart $small
$large, $small | ForEach-Object { "$_  $([math]::Round((Get-Item $_).Length / 1MB, 1)) MB" }
Remove-Item $master -ErrorAction SilentlyContinue  # (the scenes stay for -Only: delete captures\c?.* when the film is right)
