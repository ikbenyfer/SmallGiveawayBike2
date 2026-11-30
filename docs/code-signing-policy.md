# Code signing policy

Free code signing provided by [SignPath.io](https://signpath.io), certificate by [SignPath Foundation](https://signpath.org).

## What is signed

| File | Built from | Built by |
|---|---|---|
| `SmallGiveawayBikeLauncher.exe` | `tools/launcher/Launcher.cs` (this repository) | GitHub Actions, job `launcher` in `.github/workflows/build.yml` |

Only files built by GitHub Actions from this public repository are submitted for signing. Nothing is built or signed on a personal computer.

## Team roles

| Role | Who |
|---|---|
| Committers and reviewers | [ikbenyfer](https://github.com/ikbenyfer) |
| Approvers (approve each signing request) | [ikbenyfer](https://github.com/ikbenyfer) |

## What the launcher does (privacy)

The launcher installs, updates, starts and removes Small Giveaway Bike 1 and Small Giveaway Bike II on the user's PC.

- It contacts only `api.github.com` (the public releases of `ikbenyfer/SmallGiveawayBike1` and `ikbenyfer/SmallGiveawayBike2`) and GitHub's download servers.
- It sends no personal data and has no analytics or tracking.
- It writes only to `%LOCALAPPDATA%\SmallGiveawayBike1` and `%LOCALAPPDATA%\SmallGiveawayBike2`. The user's saves and settings are never deleted.
- It starts only the game executables it installed itself.

This program will not transfer any information to other networked systems unless specifically requested by the user or the person installing or operating it.
