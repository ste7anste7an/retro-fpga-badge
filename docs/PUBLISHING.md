# Publish to your GitHub

This directory is a standalone repository. Copy/push **its contents**, not the
parent development workspace. It includes the complete source, constraints,
prebuilt FPGA/ESP images, manual and browser installer. It excludes personal
NVS/flash dumps, Wi-Fi credentials, downloaded games, tool installations and
commercial system ROMs. Source origins/licenses are in THIRD_PARTY_NOTICES.md.

## Create and upload the repository

1. On GitHub create a new empty repository, e.g. `retro-fpga-badge`.
2. From this directory:

```bash
git init -b main
git add .
git commit -m "Publish combined TRS-80 and Game Boy badge firmware"
git remote add origin https://github.com/YOUR-USER/retro-fpga-badge.git
git push -u origin main
```

Use your actual GitHub username/repository in the remote. Do not run these
commands from the parent development directory. A ZIP of this directory can
also be extracted and uploaded with GitHub's web upload interface; keep folder
structure including `.github/workflows` and the prebuilt `site/firmware` files.

## Enable the online installer

1. Repository **Settings → Pages → Build and deployment → Source: GitHub Actions**.
2. Open **Actions → Publish browser installer → Run workflow** on `main`.
3. Once deployment finishes, open the URL shown in the workflow/environment:
   `https://YOUR-USER.github.io/retro-fpga-badge/`.

The workflow publishes only `site/`. Its relative URLs work under a project
subpath, so no username is hard-coded into the installer. Hosting provides the
HTTPS required by Web Serial. There is no backend service or account required
for people installing firmware. On first installation they acknowledge empty
storage initialization; the default application-only update retains user data.

## New release

1. Update `VERSION`, change sources and run tests/build.
2. Commit source plus regenerated `site/` firmware and manifests.
3. Run Pages deployment again. Optionally tag and attach a source ZIP to a
   GitHub Release. Include THIRD_PARTY_NOTICES and component licenses in source.

If you prefer manual Pages publishing, serve the contents of `site/` as your
Pages root. Pointing Pages at this repository's `/docs` folder does not deploy
the browser installer. For local preview run `python3 -m http.server 8000 --directory site`.
