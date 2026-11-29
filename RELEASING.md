# Releasing

Pushing a tag `v<version>` publishes that version to npm through `.github/workflows/publish.yml`.
That workflow runs CI first: build, a package contents check and the offline audio harness.

```sh
npm version 0.9.0-rc.1 --no-git-tag-version   # or edit package.json
git commit -am "chore: 0.9.0-rc.1"
git tag v0.9.0-rc.1
git push origin HEAD v0.9.0-rc.1
```

- Versions with a prerelease part (`-rc.N`) are published under the `next` dist-tag and marked as a prerelease on GitHub. Plain versions go to `latest`.
- The workflow fails if the tag doesn't match `package.json` or if the version is already on npm.
- A GitHub release with generated notes is created for every published tag.

## Without pushing a tag

When the tag can't be pushed from where the release is made, bump `package.json` on `main` (by PR as
usual), then run the workflow by hand from `main`: Actions → Publish to npm → Run workflow, or

```sh
gh workflow run publish.yml --ref main
```

It runs the same CI and publish steps for `main`'s `package.json` version, and the GitHub release
step creates the tag `v<version>` on that commit. It refuses to run from any other branch, or when
that tag already exists (push the tag instead, or bump the version).

## npm auth (one-time)

Publishing uses npm trusted publishing (OIDC), with no token or secret. On npmjs.com, `expo-juce` → Settings → Trusted publishing lists GitHub Actions with organization `1instinct`, repository `expo-juce` and workflow `publish.yml`, with the environment left empty. Those values have to match exactly; npm only checks them at publish time and fails with `ENEEDAUTH` or `E404`.

The repo is private, so npm provenance attestations aren't generated.
