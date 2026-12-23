# The APK as GitHub builds it, before players get it: the current commit goes to the branch `next`, Actions builds and signs it there without
# publishing, and it lands in build\release-check\next.apk (about three minutes). -Install puts it on the phone over the released one.
# When it has been seen running on a real phone: Invoke-RvGit push origin HEAD:main.     scripts\try-release.ps1 [-Install] [-Serial moto]
param([switch]$Install, [string]$Serial = 'moto', [int]$LockWait = 300)
. "$PSScriptRoot\env.ps1"
$repo = 'rockenrooster/raveform2'
if (& $RV_GIT -C $RV_ROOT status --porcelain) { throw 'commit first: GitHub builds the commit' }
$sha = (& $RV_GIT -C $RV_ROOT rev-parse HEAD).Trim()
Push-Location $RV_ROOT; try { Invoke-RvGit push -q --force origin 'HEAD:refs/heads/next' } finally { Pop-Location }
gh workflow run release.yml --repo $repo --ref next | Out-Null
$id = $null
for ($i = 0; $i -lt 60 -and -not $id; ++$i) { Start-Sleep 3; $id = gh run list --repo $repo --branch next --limit 3 --json databaseId,headSha | ConvertFrom-Json | Where-Object headSha -eq $sha | Select-Object -First 1 -ExpandProperty databaseId }
if (-not $id) { throw 'the run did not start' }
"[github] run $id for $($sha.Substring(0, 7))"
do { Start-Sleep 8; $r = gh run view $id --repo $repo --json status,conclusion | ConvertFrom-Json } while ($r.status -ne 'completed')
if ($r.conclusion -ne 'success') { gh run view $id --repo $repo --log-failed | Select-Object -Last 25; throw "the build failed" }
$to = Join-Path $RV_ROOT 'build\release-check\next'; if (Test-Path $to) { Get-ChildItem $to -Recurse -File | Remove-Item -Force }
gh run download $id --repo $repo --dir $to
$apk = Get-ChildItem $to -Recurse -Filter '*.apk' | Select-Object -First 1
Move-Item $apk.FullName (Join-Path $RV_ROOT 'build\release-check\next.apk') -Force
"[github] build\release-check\next.apk, build $(& $RV_GIT -C $RV_ROOT rev-list --count HEAD)"
if ($Install) {
    $s = Resolve-RvSerial $Serial; Assert-RvDevice $s
    $lock = Enter-RvDeviceLock $s -WaitSeconds $LockWait
    try { & $RV_ADB -s $s install -r (Join-Path $RV_ROOT 'build\release-check\next.apk') | Select-Object -Last 1 } finally { Exit-RvDeviceLock $lock }
}
