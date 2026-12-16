# Building and releasing MeshLab

Once the workflows are on `main`, open **Actions → WindowsRelease → Run workflow**.
Enter a new tag and leave `ref` at `main`, or select a branch, tag or commit
to build. Check **prerelease** for a preview. The CLI equivalent is:

```sh
gh workflow run WindowsRelease.yml -f tag=v1.2.3 -f ref=main -f prerelease=true
```

Pushing a `v*` or `MeshLab-*` tag directly publishes a **stable** release.
For a prerelease, use the form instead of pushing the tag first.
To rebuild an existing tag, enter its name in both `tag` and `ref`.
For an existing release, only matching Windows assets are replaced. The title,
notes, draft, prerelease and Latest status are preserved. The prerelease input
only applies to new releases. The workflow never moves an existing tag.

Another workflow in this repository can call the same publisher:

```yaml
jobs:
  windows:
    permissions:
      contents: write
    uses: ./.github/workflows/WindowsRelease.yml
    with:
      tag: v1.2.3
      ref: ${{ github.sha }}
      prerelease: true
```

For build checks without publishing, use **Actions → BuildMeshLab → Run workflow**.
Pull requests and pushes to `main` build Windows in both precisions and
Linux x64 in single precision. Only Windows is packaged by default.
macOS is manual only. Select **full** to build and package all eight
combinations, including Apple Silicon macOS and Linux ARM64.
