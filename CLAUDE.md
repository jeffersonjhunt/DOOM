# One Off Doom: working here

## What this is

This is a port of id Software's linuxdoom-1.10 to the OO-2 under OODOS 2.x, in C and 65816 assembly, built with the
OO-2 SDK. It is also the OO-2's **requirements engine**: the port runs in software first, then moves onto each new
capability of the machine as it lands ([docs/requirements.md](docs/requirements.md)).

The spec is [spec.md](spec.md), and the units are in [PLAN.md](PLAN.md). The research is in
[docs/findings.md](docs/findings.md). Start with the spec, then the SDK's development guide (its `README.txt` names
it: oocs `docs/oo2-development.md`) and the OODOS 2.x Programmer's Guide.

- **Done** is One Off Doom 1.0: the whole game on the OO-2 with sound and music, on the SDK of the day and the
  machine's own capabilities, its frame rate reported rather than required (PLAN.md, phase C). 30 frames a second
  is a later release's target. The coordinator recommended it and the owner accepted, 2026-12-26 (#18): "as
  recommended, start the assembly work after P2".
- **Out of scope:** publishing the WAD or anything made from it; changing an OOCS repository from here.
- **Stage:** open for extension, closed for change, as in oocs. Nothing of One Off Doom has been published: the
  software baseline (the tag `baseline-1`) was a private card for the owner. So anything here may still change.
- **Source of truth:** [spec.md](spec.md) for what the port must do, id's reference build for what DOOM does (the
  demos must sync), and the DOOM board for what is planned and decided.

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
- **The OOCS repos** (`oocs`, `oodos`, `oo-2`, `oocc`, `ooap`, `ooe-6502`) are the platform's own projects. **No
  clone of them is kept beside this one** (the owner, 2026-12-25): the port's dependency is the SDK, and it builds
  and tests with the SDK only. What the port needs to know about the platform comes from the SDK (its development
  guide, headers and README); a file of theirs can still be read from the forge when a question needs it. Never
  commit to them from here.
  - **A platform need:** first search the owning repository's issues for it. Then write it on this repo's issue for
    the need, ready to file, with a link to [docs/requirements.md](docs/requirements.md), and stop for the owner. The
    coordinator files it in the owning repository once the owner gives the word on that issue.
  - The coordinator's recommendation, accepted by the owner, 2026-12-28 (#84, item 4): "as recommended".

## Where work is tracked

- **In Gitea, not in this repo,** by the process in oocs's `AGENTS.md` ("Where work is tracked"):
  - plans, the owner's decisions (quoted, with the date), reviews and the backlog are issues in this repo, on the
    **DOOM board**. Its columns are Backlog, Next, In progress, Waiting on owner, Ready to merge and Done.
  - An issue names what it waits on (its dependencies) and its milestone.
- **Each unit of [PLAN.md](PLAN.md) has an issue.** PLAN.md says what a unit is; the issue says where it stands.
- A branch names its issue (`feat/12-d0-scaffold`), and its pull request says `Closes #12`. **The owner merges.**
- Agents push and comment as their own Gitea accounts (`claude-coord`, `claude-builder`), never with the owner's
  key. Tokens come from the private env file, never printed.
- New issues use the templates in `.gitea/ISSUE_TEMPLATE/`. A pull request's body follows
  `.gitea/PULL_REQUEST_TEMPLATE.md`, also when it is opened by a tool: its "Documents checked" line is required.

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
- **Bulk data goes from its file straight to the card by DMA** (`vid_fload`, `snd_fload`), never through the CPU or
  the program's RAM. The owner has said it three times (issues 2, 7 and 14; dates UTC): 2026-12-19, "use the DMA
  file load to load the 512kb from a file"; 2026-12-19, "put the directly into the video card with dma load from
  disk"; 2026-12-23, "why would the CPU be envolve at all in feeding music? That should be done via DMA and cached
  in teh Sound Card." Each was on its own unit's issue, and D5's first plan recommended against the second.
- **A unit's plan says what the hardware will replace:** for each piece, whether the OO-AP, the video card, OOGS or
  the next SDK is expected to take it over. A platform limit that would cost a workaround goes to the owner first,
  as a numbered question with its requirement's number: ask the platform to change, or work around it. This port is
  the requirements engine, yet D5's first plan worked around the missing 320-wide layer (requirement V1) until the
  owner asked (2026-12-20, issue 10: "how much of this work gets repalced later on by OOAP or the Video Card?").

## What verify means here

- **The emulator is the target.** The demos syncing on the card is the proof that the game logic works. The host
  build proves only the C.
- **Prove each new check can fail:** plant a fault (an off-by-one in `P_Random`, a wrong palette entry), see the test
  catch it, then take the fault out. Must-fail cases and pinned sizes, counts or times are not committed. Speed is
  reported on the issue and in the pull request, never pinned.
- **A routine's proof is a planted fault caught by the existing tests.** The owner, 2026-12-27 (#73; quoted on #84),
  when P3b's compare modes failed on bugs in their own replay: "what are we actually trying to prove here, this is
  starting to smell like testing scope creep."
  - The coordinator's recommendation, accepted by the owner the same day (#73, and #84's harvest): a routine is
    proved by a planted fault that the existing tests catch (the demos' sync, the save test, the host's sync). A
    compare mode is written only when that can't be shown, and only after asking the owner. Cheap host tests that
    reach values the demos can't are fine, as P3b's of `P_UpdateSpecials` over a range of `leveltime`s.
- **A pixel test that compares nothing fails.** Check that the sampled points differ in colour.
- **Test by category** (#45): `make check` as you go, the categories the diff selects; the gate, every category
  from clean, once at the branch's end, before claiming a unit: a run on the fleet's Actions runner (below;
  [docs/BUILD.md](docs/BUILD.md#on-the-runner)).
- **What the gate takes:** `make gate` from clean took 34 minutes at #45 and 45.5 minutes at D11 (#16);
  `make demotest-full`, for a milestone only, 73 minutes as three emulators side by side on a build host. Reported,
  not pinned. A run well past these is said to the owner, with what it waited on.
- **Say where a slow test's time goes.** Before a test that takes more than a few minutes is kept, or its time
  limit raised, show the split between the port's code and the test's own, from a run with the test's
  instrumentation on and off. At D4 the test's own checksum cost four times the frame's drawing, and the first
  answer was a longer limit (the owner, 2026-12-20, issue 9: "don't raise the limit, the testing is far too long").
- **A missing WAD fails the test.** It never skips. A worktree has no `private/`, so link it with one directory
  symlink. A job on the runner has none either: there the Makefile links `private/DOOM.WAD` to the builder image's
  copy.
- **On any test failure: stop,** write down what failed and the fix you propose, and ask before changing code or
  tests.

## How work is run, and how it reaches the owner

The lifecycle is the **`sdlc` skill**. The port as a whole is a campaign: its record is `.sdlc/campaign.json`.
Each unit is tier `undeployed`: it builds files that are verified in the emulator, and ships nothing to a runtime.
A unit's state is `.sdlc-state.json` at its worktree's root (gitignored). The software baseline (D11) and the
release (X7) go to the owner for acceptance before they are called done.

**The coordinator only coordinates; builders build** (the owner, 2026-12-24). `claude-coord` plans, briefs and
checks the builders and talks to the owner; a unit's code, tests and docs are built by a builder (`claude-builder`)
from the coordinator's brief; reviews are done by read-only reviewers, who change nothing.

**Heavy runs (the gate, the demos drawn, the profile's scenes) are jobs on the fleet's Actions runner,** in this
repository's own builder image (`tools/builder/Dockerfile`), started with the sdlc skill's `forge.py` (the owner,
2026-12-28, #86: "nothing should use gate.sh anymore when we are done";
[docs/BUILD.md](docs/BUILD.md#on-the-runner)).

- **The gate of record is such a run,** from the worktree at the commit to gate:

      forge.py gate start DOOM --ref BRANCH --sha "$(git rev-parse HEAD)" --args "NAME..."    # prints the run
      forge.py gate wait DOOM RUN --limit 1500     # 0 passed, 1 ended and did not pass, 4 still going

  - **Whoever starts the run names what it tests.** `--args` is category names: `static unit input cards screen
    host logic`. `python3 -I tools/testmap.py --show`, at the desk where the history is, prints them for the branch
    (its last line, `names: ...`). With no `--args` it is every category but slow, from clean. `--args slow` is
    the release check (`demotest-full`), a run of its own. A name that is none of these stops the run before
    anything is tested.
  - **The mark `gate` on the commit is the record;** it says the names. There is no other gate: when the runner is
    out of reach, the gate waits for it.
- **A timed or profile run** is `forge.py gate start DOOM ... --cmd "..."` (`--cmd "make scene-e3"`): a try, which
  leaves no mark. A gate shares its build host with one other job (gate scaffold 4, #94). The profile's figures
  (`make profile`, the scenes) count the card's own time, not the host's, so they compare from such a run; what
  counts the host's time (the gate's per-category times, the host build's counting) is compared only from runs
  started with `--quiet-host` ([tools/builder/README.md](tools/builder/README.md#a-quiet-host-for-a-timed-step)).
- **The image holds everything a job needs:** the SDK, the host toolchain, `lame` (the need on issue 1's list, met
  here), the reference build's machine and the WAD. A tool the gate needs is added to that Dockerfile, by a pull
  request here.
- **At a desk** `make check`, a single test target and `make gate` still run, where the machine has the SDK, `lame`,
  Docker and the WAD; they are not the gate of record.

<!-- sdlc:begin -->
tracker: gitea
roles.coordinator: claude-coord
roles.builder: claude-builder
release.merge_by: host
verify.require_negative: true
skill.min_version: 1.14.0
setup.roles: coordinated
setup.model: oocs
milestone.current: One Off Doom 1.0
harvest.last: Requirements
setup.accepted: 2026-12-25
<!-- sdlc:end -->

### What is copied from the model, oocs

- **Modelled on oocs** (`setup.model`). Copied from it: tracking on a Gitea board with issues, templates and the
  owner's decisions quoted; the two agents' accounts and the coordinator and builder roles; the owner merging pull
  requests into a protected `main`; heavy runs on a build host (the fleet's gate tool then; since 2026-12-28 the
  fleet's Actions runner, as the OOCS repositories', #86); acceptance cards with a beta build number. Left out: release
  trains (a unit merges by itself; there is one campaign), the assets site (nothing is published), and the
  family's pins. Not copied at first, and corrected on 2026-12-24 (#16): the builders.
- **Where it stands** (`milestone.current`): the board's milestones are Software baseline (done, accepted
  2026-12-24), Requirements (done: P1, P2, P3, S4 and its side units, harvested on #84) and **One Off Doom 1.0**
  (X1 to X9, with X6 as #77, and #80; now). Move the setting, and harvest (the skill's `references/harvest.md`), when
  a milestone closes.
- **How a build reaches the owner:** a card image in the workspace's `images/` folder for each pull request and
  milestone (above), and for a milestone an acceptance card with its build number and a list of what to try, on
  the unit's issue. The owner merges; that is the acceptance of a pull request.
