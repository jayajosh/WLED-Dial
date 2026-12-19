# WLED Dial project page

GitHub renders `README.md` on the repository front page. Keep the `site/images` directory alongside it so the banner, badges and three dial illustrations display correctly.

Open `site/index.html` in a browser to preview the interactive version locally. The simulator uses sample data. Its only saved preference is light or dark mode.

## Optional GitHub Pages site

1. Put the files on the repository’s default branch. Keep firmware and local configuration outside `site/`.
2. Under **Settings → Pages**, set the publishing source to **GitHub Actions**.
3. Under **Actions**, choose **Publish dial demo** and select **Run workflow** on the default branch.
4. Find the deployed URL on the completed job. Add it to the repository’s About panel if you want visitors to find the demo there.

The workflow only runs on manual request and uploads `site/`. A normal push does not publish the demo. The README and the HTML page are standalone files. Update both when features change, and update the version badge in `site/images/badges/firmware.svg`.

See [GitHub’s Pages workflow guide](https://docs.github.com/en/pages/getting-started-with-github-pages/using-custom-workflows-with-github-pages).
