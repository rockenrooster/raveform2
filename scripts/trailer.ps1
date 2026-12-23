# The game in seventy seconds with its own sound: eight scenes played by the bot, cut on the bar.
#   scripts\trailer.ps1 [-NoBuild]   -> captures\raveform2-film.mp4 (1920x864), captures\raveform2-film-small.mp4 (1280x576, for sending)
# The picture is a fast phone's: the light path at a high resolution.
param([switch]$NoBuild)
. "$PSScriptRoot\env.ps1"
if (-not $NoBuild) { & "$PSScriptRoot\build.ps1" -Target raveform2 }
$q = '--bot steady --tier 2 --lite --msaa 1'
$scenes = @(  # name, seconds (whole bars), arguments
    @('c0', 3.934, "--scene game --screen title --seed 3 $q"),
    @('c1', 11.803, "--scene play --record 1 --phase part1 --at 16 --seed 3 $q"),
    @('c2', 7.869, "--scene play --record 1 --phase boss --at 16 --seed 5 --cuts harmony:2,splash:1 $q"),
    @('c3', 13.125, "--scene play --record 7 --phase part2 --at 0 --seed 5 --cuts harmony:2,splash:1,sequencer:1,hype $q"),
    @('c4', 8.372, "--scene play --record 8 --phase boss --at 32 --seed 5 --cuts random:14 $q"),
    @('c5', 6.857, "--scene play --record 6 --phase part2 --at 32 --seed 9 --cuts random:9 $q"),
    @('c6', 10.746, "--scene play --record 9 --phase boss --at 32 --seed 5 --cuts random:16 $q"),
    @('c7', 7.742, "--scene play --record 5 --phase bossdead --at 0 --seed 6 --cuts random:8 $q"))
$dir = Join-Path $RV_ROOT 'captures'
$in = @(); $f = ''; $i = 0; $total = 0.0
foreach ($c in $scenes) {
    & "$PSScriptRoot\film.ps1" $c[0] -NoBuild -KeepSound -Seconds $c[1] -A $c[2] | Select-Object -Last 1
    $n = Join-Path $dir $c[0]
    $d = [math]::Round([int]($c[1] * 60) / 60, 4); $total += $d
    $in += @('-i', "$n.mp4", '-f', 'f32le', '-ar', '48000', '-ac', '2', '-i', "$n.f32")
    $f += "[$(2 * $i)`:v]setpts=PTS-STARTPTS[v$i];[$(2 * $i + 1)`:a]atrim=0:$d,asetpts=PTS-STARTPTS,afade=t=in:d=0.012,afade=t=out:st=$([math]::Round($d - 0.02, 3)):d=0.02[a$i];"
    $i++
}
$f += (0..($i - 1) | ForEach-Object { "[v$_][a$_]" }) -join ''
$f += "concat=n=$i`:v=1:a=1[v][a];[v]fade=t=in:d=0.3,fade=t=out:st=$($total - 1.0):d=1.0[vo];[a]volume=-1dB,afade=t=out:st=$($total - 1.2):d=1.2[ao]"
$master = Join-Path $dir 'film_master.mkv'
ffmpeg -hide_banner -loglevel error -y @in -filter_complex $f -map '[vo]' -map '[ao]' -c:v libx264 -preset fast -crf 12 -pix_fmt yuv420p -c:a pcm_f32le $master
foreach ($v in @(@('raveform2-film', '1920:864', '9000k'), @('raveform2-film-small', '1280:576', '3050k'))) {
    $log = Join-Path $dir "pass_$($v[0])"; $to = Join-Path $dir "$($v[0]).mp4"
    ffmpeg -hide_banner -loglevel error -y -i $master -an -vf "scale=$($v[1]):flags=lanczos" -c:v libx264 -preset slow -b:v $v[2] -pass 1 -passlogfile $log -pix_fmt yuv420p -f null NUL
    ffmpeg -hide_banner -loglevel error -y -i $master -vf "scale=$($v[1]):flags=lanczos" -c:v libx264 -preset slow -b:v $v[2] -maxrate 14000k -bufsize 20000k -pass 2 -passlogfile $log -pix_fmt yuv420p -c:a aac -b:a 192k -movflags +faststart $to
    "$to  $([math]::Round((Get-Item $to).Length / 1MB, 1)) MB"
}
Remove-Item (Join-Path $dir 'pass_*'), $master, (Join-Path $dir 'c?.mp4'), (Join-Path $dir 'c?.f32') -ErrorAction SilentlyContinue
