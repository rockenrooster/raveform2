# The release key: made once, in keys\ (git-ignored, never committed), and given to the GitHub release workflow as four encrypted
# secrets. Back the keystore and its password up: a build signed with another key cannot update an installed copy.
#   scripts\release-key.ps1 -Generate      a random password, never printed, kept beside the keystore in keys\
#   scripts\release-key.ps1                keytool asks for a password of your own
#   -SecretsOnly: the keystore exists, give it to GitHub again.   -NoBuild: do not start a release build.
param(
    [string]$Keystore = (Join-Path (Split-Path $PSScriptRoot) 'keys\raveform2-release.keystore'),
    [string]$Alias = 'raveform2',
    [string]$Repo = 'rockenrooster/raveform2',
    [switch]$SecretsOnly,  # the keystore exists: only set the secrets again
    [switch]$NoBuild,      # set the secrets without starting a build
    [switch]$Generate      # make the password at random (no prompts)
)
$PasswordFile = [IO.Path]::ChangeExtension($Keystore, '.password.txt')
. "$PSScriptRoot\env.ps1"
$keytool = Join-Path $RV_JDK 'bin\keytool.exe'
$gh = (Get-Command gh -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source

function Set-GhSecret([string]$Name, [string]$Value) {
    # The value goes to gh's standard input as it is (no newline added, never on a command line).
    $psi = [Diagnostics.ProcessStartInfo]::new($gh)
    foreach ($a in @('secret', 'set', $Name, '-R', $Repo)) { $psi.ArgumentList.Add($a) }
    $psi.RedirectStandardInput = $true
    $psi.UseShellExecute = $false
    $p = [Diagnostics.Process]::Start($psi)
    $p.StandardInput.Write($Value)
    $p.StandardInput.Close()
    $p.WaitForExit()
    if ($p.ExitCode -ne 0) { throw "gh secret set $Name failed ($($p.ExitCode))" }
}

if (-not $SecretsOnly) {
    if (Test-Path $Keystore) { throw "$Keystore exists and may be the key in use: keep it (-SecretsOnly uploads it again)" }
    New-Item -ItemType Directory -Force (Split-Path $Keystore) | Out-Null
    if ($Generate) {
        if (Test-Path $PasswordFile) { throw "$PasswordFile exists: keep it" }
        $bytes = [Security.Cryptography.RandomNumberGenerator]::GetBytes(24)
        [IO.File]::WriteAllText($PasswordFile, [Convert]::ToBase64String($bytes))
        Write-Host "[key] creating $Keystore with a random password (in $PasswordFile, not printed)"
        & $keytool -genkeypair -keystore $Keystore -storetype PKCS12 -alias $Alias -keyalg RSA -keysize 4096 -validity 10000 `
            -dname 'CN=RAVEFORM2' -storepass:file $PasswordFile
    } else {
        Write-Host "[key] creating $Keystore (keytool asks for a new password, twice)"
        & $keytool -genkeypair -keystore $Keystore -storetype PKCS12 -alias $Alias -keyalg RSA -keysize 4096 -validity 10000 -dname 'CN=RAVEFORM2'
    }
    if ($LASTEXITCODE -ne 0) { throw 'keytool failed' }
}
if (-not (Test-Path $Keystore)) { throw "no keystore at $Keystore" }

$bstr = [IntPtr]::Zero
try {
    if ($Generate -or ($SecretsOnly -and (Test-Path $PasswordFile))) {
        $env:RV_KEY_CHECK = [IO.File]::ReadAllText($PasswordFile)
    } else {
        $secure = Read-Host -AsSecureString "[key] the keystore's password, once more, for GitHub"
        $bstr = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secure)
        $env:RV_KEY_CHECK = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($bstr)
    }
    $cert = & $keytool -list -v -keystore $Keystore -storepass:env RV_KEY_CHECK -alias $Alias 2>&1
    if ($LASTEXITCODE -ne 0) { throw "that password does not open $Keystore (or it has no key '$Alias')" }
    Set-GhSecret 'RV_KEYSTORE_BASE64' ([Convert]::ToBase64String([IO.File]::ReadAllBytes($Keystore)))
    Set-GhSecret 'RV_KEYSTORE_PASSWORD' $env:RV_KEY_CHECK
    Set-GhSecret 'RV_KEY_PASSWORD' $env:RV_KEY_CHECK  # (a PKCS12 keystore's key has the keystore's password)
    Set-GhSecret 'RV_KEY_ALIAS' $Alias
} finally {
    Remove-Item Env:RV_KEY_CHECK -ErrorAction SilentlyContinue
    if ($bstr -ne [IntPtr]::Zero) { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($bstr) }
}
$sha = ($cert | Select-String -Pattern 'SHA256:\s*(\S+)' | Select-Object -First 1).Matches.Groups[1].Value
$sha = $sha.Replace(':', '').ToLowerInvariant()  # (as the release notes print it)
Write-Host "[key] the four secrets are set on $Repo; the certificate's SHA-256: $sha"
Write-Host "[key] back up $Keystore and its password (not in the repository): without them no later build can update an installed copy"
if (-not $NoBuild) {
    gh workflow run release.yml -R $Repo --ref main
    if ($LASTEXITCODE -ne 0) { throw 'gh workflow run failed' }
    Write-Host "[key] a release build has started: gh run watch -R $Repo"
}
