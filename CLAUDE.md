# One Off Doom: working here

This is a port of id Software's linuxdoom-1.10 to the OO-2 under OODOS 2.x, in C and 65816 assembly, built with the
OO-2 SDK. It is also the OO-2's **requirements engine**: the port runs in software first, then moves onto each new
capability of the machine as it lands ([docs/requirements.md](docs/requirements.md)).

The spec is [spec.md](spec.md), and the units are in [PLAN.md](PLAN.md). The research is in
[docs/findings.md](docs/findings.md). Start with the spec, then oocs's `docs/oo2-development.md` and the OODOS 2.x
Programmer's Guide.

## Where things are

- **This repo:** `DOOM` on the Gitea server, which is `origin`. It is public, so nothing private goes in it: no
  host names, home paths, bucket names, personal details or credentials (oocs `AGENTS.md`, "Content").
- **id's source** is imported into `doom/` unchanged at D1 (THIRD-PARTY.md). Every change after that is a diff
  against id's code.
- **The WAD is never committed or published, and neither is anything made from it.** It comes from the private
  assets bucket. Its location is in a private settings file outside the repo, named by `DOOM_WAD_URI`
  ([docs/BUILD.md](docs/BUILD.md#the-wad)).
  - **Testing with it is fine.** The owner, 2026-12-18: "you can use WAD for testing, we just dont want to make it
    avaialbe on the website or in a "release" version." So tests and local cards use it freely, but neither it nor a
    card that carries it goes on a website or into a release.
- **The SDK:** `OO2SDK`, at the version pinned in the README ([docs/BUILD.md](docs/BUILD.md)).
- **The OOCS repos** (`oocs`, `oodos`, `oo-2`, `oocc`, `ooap`, `ooe-6502`) are for reading only, at `origin/main`.
  Never commit to them from here. When the port needs something from them, it goes on this repo's issue for the
  need, with a link to [docs/requirements.md](docs/requirements.md). Then stop for the owner, who files it in the
  other repo.

## Where work is tracked

- **In Gitea, not in this repo,** by the process in oocs's `AGENTS.md` ("Where work is tracked"):
  - plans, the owner's decisions (quoted, with the date), reviews and the backlog are issues in this repo, on the
    **DOOM board**. Its columns are Backlog, Next, In progress, Waiting on owner, Ready to merge and Done.
  - An issue names what it waits on (its dependencies) and its milestone.
- **Each unit of [PLAN.md](PLAN.md) has an issue.** PLAN.md says what a unit is; the issue says where it stands.
- A branch names its issue (`feat/12-d0-scaffold`), and its pull request says `Closes #12`. **The owner merges.**
- Agents push and comment as their own Gitea accounts (`claude-coord`, `claude-builder`), never with the owner's
  key. Tokens come from the private env file, never printed.
- New issues use the templates in `.gitea/ISSUE_TEMPLATE/`.

## How to work

- **One worktree per unit:** `DOOM.worktrees/<branch>`, a sibling of this repo, on the issue's branch. Never work on
  `main`.
- **id's code stays recognisable.** Change it in place, as small diffs, and mark each non-obvious change with
  `/* OO-2: why */`. Don't reformat or reorganise id's files.
- **Every assembly routine keeps a C reference,** and a test that compares the two.
- **Generated data is made by `tools/`** from the WAD, into `build/`. It is never edited by hand and never committed.
- **Python** tools run as `python3 -I`, with the standard library unless `tools/requirements.txt` says otherwise.
- **For each pull request and milestone,** copy the verified card to the workspace's `images/` folder as
  `doom-<unit>-<pr or name>.img`, so the owner can follow the port on their emulator (the owner, 2026-12-19). It
  carries the WAD: it is private, so never upload or share it.
- **DOOM is an OODOS bundle,** `DOOM.APP`, with everything it needs inside it: `COMMAND.816` and its data (the
  owner, 2026-12-19).

## What verify means here

- **The emulator is the target.** The demos syncing on the card is the proof that the game logic works. The host
  build proves only the C.
- **Prove each new check can fail:** plant a fault (an off-by-one in `P_Random`, a wrong palette entry), see the test
  catch it, then take the fault out. Must-fail cases and pinned sizes, counts or times are not committed. Speed is
  reported on the issue and in the pull request, never pinned.
- **A pixel test that compares nothing fails.** Check that the sampled points differ in colour.
- **Test by category** (#45): `make check` as you go, the categories the diff selects; `make gate`, every category
  from clean, once at the branch's end, before claiming a unit ([docs/BUILD.md](docs/BUILD.md)).
- **A missing WAD fails the test.** It never skips. A worktree has no `private/`, so link it with one directory
  symlink.
- **On any test failure: stop,** write down what failed and the fix you propose, and ask before changing code or
  tests.

## SDLC

The lifecycle is the **`sdlc` skill**. The port as a whole is a campaign: its record is `.sdlc/campaign.json`.
Each unit is tier `undeployed`: it builds files that are verified in the emulator, and ships nothing to a runtime.
A unit's state is `.sdlc-state.json` at its worktree's root (gitignored). The software baseline (D11) and the
release (X7) go to the owner for acceptance before they are called done.

**The coordinator only coordinates; builders build** (the owner, 2026-12-24). `claude-coord` plans, briefs and
checks the builders and talks to the owner; a unit's code, tests and docs are built by a builder (`claude-builder`)
from the coordinator's brief; reviews are done by read-only reviewers, who change nothing. Heavy runs (the gate, the
demos drawn, the profile's scenes) go to a build host through oocs's `tools/gate.sh --host` (the owner, 2026-12-24;
[docs/BUILD.md](docs/BUILD.md#on-a-build-host)).

<!-- sdlc:begin -->
tracker: gitea
roles.coordinator: claude-coord
roles.builder: claude-builder
release.merge_by: host
verify.require_negative: true
<!-- sdlc:end -->
