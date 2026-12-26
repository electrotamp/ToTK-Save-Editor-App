# Releasing ToTK Save Editor

Every release goes through all of these steps, however small it is. Publish only
with `scripts/release.sh`, which refuses to continue if a check fails. The checks
need Python, devkitPro and clang-format.

## Once per clone

    git config core.hooksPath scripts/hooks
    git -C lib/borealis apply ../../scripts/borealis.patch

The first line makes every push run the release check. The second applies this
project's changes to Borealis; after changing `lib/borealis`, refresh the patch:

    git -C lib/borealis diff -- library > scripts/borealis.patch

Create `scripts/release_check_private.txt` with one private word per line, such
as names, nicknames, device names and email names, and words that have no place
in the project. Git ignores it.

## Every release

1. Set the version in `CMakeLists.txt`, and add its section to `CHANGELOG.md`.
2. Bring `README.md` up to date with what changed, and read the changes as
   described below.
3. Build with `scripts/build_save_editor.sh`.
4. Install that exact file on a console and use it: load a save, edit it, save it
   and load it again.
5. On a console, update to the new build from the previous release, and check that
   the new build can itself download and install an update.
6. Start it once on an SD card that never had the app.
7. Read the log from that console. It must not name a person, account or console.
8. Check that anything new that uses the network stays HTTPS only, verifies
   certificates and sends nothing about the user.
9. Write the release notes, then run the checks:

       bash scripts/release.sh NOTES.md totk-save-editor.log

10. Look at the notes, any pictures and any issue replies once more for personal
    details. The check reads text and picture metadata, not what a picture shows.
11. Commit, push to `main`, and run the same command with `--publish`.

## Reading the changes

Read everything that changed since the last release, and fix what a script can't
judge:

- Only code and files that the released app uses. No old versions of a screen,
  experiments, test code, developer menus or research notes.
- Names say what things are. Control flow is direct, and there are no layers or
  options that nothing needs.
- Comments are short and explain why something surprising is done. They don't
  repeat the code, tell its history or say who asked for it.
- Text in the app and in these files is plain and correct.
- Nothing refers to the tools or conversations it was made with.
- Copyright and credits of others stay as they are. Leave their code alone,
  except for the changes in `scripts/borealis.patch`.
- Saves and settings made with earlier versions still work.

After a cleanup, build it and use it on a console before releasing. A cleanup can
break things like any other change.

## What the check covers

`scripts/release_check.py` reads every file git would publish, commits that are
not public yet, the built NRO with everything bundled in it, the notes and the
console log. It stops on:

- names and other private words, personal folders and local project paths
- private network addresses, email addresses and console serial numbers
- passwords, tokens and private keys
- picture metadata, such as where, when or by whom it was made
- saves, blueprints, logs, keys and builds that don't belong in the repository
- log lines that would record a person or console
- a version without a changelog entry, an NRO older than its source, or a
  Borealis patch that doesn't match

It also runs `scripts/code_check.py`, which stops on:

- source files that aren't built, headers and functions nothing uses, data the
  app never opens and unexpected files
- dates, work notes, history and commented-out code in comments, and comments
  longer than ten lines
- build switches nobody sets, and mentions of files that don't exist
- formatting that differs from `.clang-format`

If a hit really is fine to publish, add it with a reason to
`scripts/release_check_allow.txt`.
