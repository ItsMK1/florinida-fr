# Release QA

Before pushing a release to GitHub, including an installer-only update or a replacement asset on an existing tag, have a second agent independently QA the exact release candidate.

- Give the reviewer the final files, intended version, release notes and changes to verify. For a Windows installer, the reviewer must open the packaged executable, inspect the visible title and version, and exercise the affected user flow in a disposable installation.
- Have the reviewer record what they tested, the result, and the SHA-256 of each artifact approved for upload. Resolve any release-blocking finding and have the reviewer retest before pushing.
- Publish the approved bytes. If an artifact is rebuilt or modified after sign-off, send the replacement back for QA. After upload, verify the public download against the approved hash.
