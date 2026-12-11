# Apply patch (cloud) - TRACK_APP_APPLYPATCH

How a TRACK round reaches `track-app` when there is no local git (Tobias' Mac took water 2026-12-06).

1. Claude builds and tests the round in its cloud simulator (strict flags with the Windows macros, chaos plan).
2. Claude opens an issue titled `[patch] R<nr>: ...` through the GitHub connector ("Claude Github MCP Connector",
   installed on F4MES 2026-12-11). The body carries three fenced blocks:
   - `patch-meta`: `base: <sha of track-app>` and `mode: check | apply`
   - `commit-message`: the whole commit message (first line = subject with the R-number - the release label)
   - `diff-gz-b64`: `git diff | gzip -9 | base64`
3. `.github/workflows/apply-patch.yml` (it runs from the default branch, master - issue events always do; the
   same file is on track-app) checks base = track-app's head and `git apply --check`, and in apply mode commits
   (F4MES, noreply), pushes to track-app and starts build.yml, which releases `track-app-latest` as always.
   It answers on the issue (CHECK OK / APPLIED <sha> / FAILED) and closes it.

Small files (docs like this one) can also be written straight through the connector. Workflow files cannot
(the connector has no `workflows` permission) and big files (trackengine.cpp, 2.6 MB) go as a diff.
