# WLED Dial project page

GitHub renders `README.md` on the repository front page. Keep the `site/images` directory alongside it so the banner, badges and three dial illustrations display correctly.

The [project site](https://jayajosh.github.io/WLED-Dial/) has two separate entry points. **Try the dial** uses simulated lights. The [USB installer](https://jayajosh.github.io/WLED-Dial/install/) uses Web Serial with a real CrowPanel. See the [build guide](../docs/BUILD.md#usb-web-installer) to preview both locally.

## Deploy with GitHub Pages

1. Verify the source on the default branch. Keep local settings, private backups and compiled images out of Git.
2. Under **Settings → Pages**, set the publishing source to **GitHub Actions**.
3. Under **Actions**, choose **Publish WLED Dial site** and select **Run workflow** on the default branch. Leave **Include the verified USB installer firmware** checked to build the public `room` image. Clearing it publishes the demo and disables installation, replacing any previously hosted firmware.
4. Verify the deployment URL, the README links and the installer version. Check the browser downloads against the hashes in the build log. A deployment never connects to a serial port.

The workflow only runs on manual request and uploads `site/`. Firmware comes from a temporary copy of the public inputs. The builder generates `site/install/dist/` during deployment and checks the installer before the upload. A failed build leaves the existing deployment in place.

See [GitHub’s Pages workflow guide](https://docs.github.com/en/pages/getting-started-with-github-pages/using-custom-workflows-with-github-pages).
