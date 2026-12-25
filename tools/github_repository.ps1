# Purpose: Resolve a credential-free GitHub repository consistently for audit and workflow tools.
# Inputs: Optional owner/repo override and the absolute repository checkout root.
# Outputs: Returns owner/repo or throws without exposing rejected remote text.
function Resolve-GitHubRepository {
    param([string]$Repository, [Parameter(Mandatory = $true)][string]$RepositoryRoot)

    # Use absolute anchors so a trailing newline cannot become part of a remote or override.
    $slugPattern = '\A(?<owner>[A-Za-z0-9_.-]+)/(?<repo>[A-Za-z0-9_.-]+)\z'
    if (-not [string]::IsNullOrWhiteSpace($Repository)) {
        $parsed = [regex]::Match($Repository, $slugPattern)
        if (-not $parsed.Success -or $parsed.Groups['owner'].Value -in @('.', '..') -or
            $parsed.Groups['repo'].Value -in @('.', '..')) {
            throw 'Repository must use owner/repo form.'
        }
        return $Repository
    }

    $remote = (git -C $RepositoryRoot config --get remote.origin.url)
    if ($LASTEXITCODE -ne 0) {
        throw 'Cannot resolve GitHub repository because reading remote.origin.url failed.'
    }
    if ($null -eq $remote -or ($remote -is [string] -and [string]::IsNullOrWhiteSpace($remote))) {
        throw 'Cannot resolve GitHub repository because remote.origin.url is unset.'
    }

    # Admit only a complete explicit transport prefix. No arbitrary HTTPS userinfo,
    # SSH user, port, query, fragment, or URL normalization can introduce a slug.
    if ($remote -is [string]) {
        $remoteSlugPattern = '\A(?<owner>[A-Za-z0-9_.-]+)/(?<repo>[A-Za-z0-9_.-]+?)(?i:\.git)?\z'
        foreach ($prefix in @('https://github.com/', 'ssh://git@github.com/', 'git@github.com:')) {
            if ($remote.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)) {
                $parsed = [regex]::Match($remote.Substring($prefix.Length), $remoteSlugPattern)
                if ($parsed.Success -and $parsed.Groups['owner'].Value -notin @('.', '..') -and
                    $parsed.Groups['repo'].Value -notin @('.', '..')) {
                    return $parsed.Groups['owner'].Value + '/' + $parsed.Groups['repo'].Value
                }
                break
            }
        }
    }
    throw 'Cannot parse GitHub repository from remote.origin.url; use a credential-free GitHub remote or explicit owner/repo.'
}
