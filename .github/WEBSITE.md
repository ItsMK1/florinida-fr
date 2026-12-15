# First Responder on florinida.web.app

The [First Responder page](https://florinida.web.app/fr) reads a public JSON feed hosted on GitHub Pages. The workflow refreshes it when a stable GitHub release is published. Keep the numeric tag format v0.5.1 or v0.5.1.1 and the release commit on main. The latest stable release on GitHub determines what visitors see. Drafts and prereleases are excluded.

The workflow reads the release description, then RELEASE-NOTES.md and README.md from the tag. Keep the launcher table in the install section of README.md and include the game build in the release introduction. The feature list defaults to the gameplay sections of the README. Keep the changelog under a heading such as `## Changelog since 0.5.1`.

For precise website wording, include any of these headings in the release description with one short bullet per item below it.

- `## Features` lists the current feature set. Use `- Name — Description` for each feature.
- `## Supported builds` lists compatible game versions, platforms and launchers.
- `## Changelog` describes this update.
- `## Future plans` or `## Roadmap` lists announced plans. Omit it if none have been announced.

Keep testing and known issues on separate lines beginning with `**Verification.**` and `**Known issues.**`. Neither becomes a roadmap promise.

After correcting an existing release description, run **Publish Florinida First Responder release details** from Actions on main to refresh it. A release published by a separate workflow with its default GITHUB_TOKEN also needs an explicit workflow dispatch. The build fails before deployment if required data is missing, keeping the previous public feed in place.
