# Claude Code Guidelines

## Read this with SKILL.md

Also read [`SKILL.md`](SKILL.md) at session start. It holds cross-context conventions
that the VSCode extension does not auto-load — notably the **TDD pairing contract**.

**Division of labour.** SKILL.md holds how we work together: the pairing protocol, the
collaboration modes, and what this project is. CLAUDE.md holds how the repository works:
git and issue workflow, structure, style, and the design patterns. Neither file should
restate the other — where a rule belongs to one, the other links to it.

**Precedence, when two sources disagree.** The repository itself wins: `.clang-format`,
`.clang-tidy`, `.markdownlint-cli2.jsonc`, `CMakePresets.json` and
`.github/workflows/ci.yml` are executable and cannot drift from what actually happens.
Below that, CLAUDE.md and SKILL.md within their own halves as divided above. A briefing
in conversation outranks both — it is the most recent intent — but say so when it
contradicts a file, so the file gets fixed rather than quietly bypassed.

## Git Workflow

All changes to `main` must go via a pull request — direct pushes are blocked by branch protection.

**Branch naming:** `<type>/<short-description>` — e.g. `feat/clang-preset`, `ci/pin-action-shas`

**Merge strategy:** Squash merge only. This keeps a linear history on `main` and means the PR title
becomes the single commit message — so the PR title must follow Conventional Commits format (see below).

**Before raising a PR — see [docs/local-checks.md](docs/local-checks.md)** for the
full tiered pre-PR check budget. One-line summary:

- Per-commit: `debug` build + tests for the matching preset (~30–60 s)
- Pre-push (only when production source or a public header changed): `clang-format` reflow, then `scripts/misra_renumber.py --apply` — in that order because the reflow moves the lines the renumbering annotates. The script works from the diff, so it takes seconds. A suppression it cannot move leaves its finding unsuppressed at the new line, and CI's MISRA lane fails on it there
- Pre-push (only when a file was added under `Core/` or `Platform/`): `scripts/check_spdx_headers.py` (~1 s)
- Pre-push (only when a header was added, renamed or removed under `Core/Interface/` or `Platform/VxWorks64/Interface/`): make the same change in `Bdd/Targets/VxWorks64/BddTargetVxWorks64Headers.c`, then `scripts/check_vxworks64_header_proof.py` (~1 s)
- Pre-push (only when a tunable was added to `SolidSyslogTunablesDefaults.h`, a tunable's default changed, or `zephyr/Kconfig` changed): `scripts/check_zephyr_kconfig.py` (~1 s)
- Pre-push (only when a `.c` was added or removed under `Core/Source/` or `Platform/*/Source/`, or a pack's `target_sources` changed): regenerate `docs/generated/` and assert it — `analyze-manifest` both diffs it and checks it against the tree (~1 min)
- Pre-push (only when Markdown changed): markdownlint over the changed `.md` files (~5 s)
- Pre-push (only when a whole new pack was added under `Platform/`): clang-tidy over it — the one case where pre-empting the tidy lanes pays (~2 min)
- Everything else (`tidy` otherwise, `sanitize`, `coverage`, IWYU, Windows, BDD, integration, FreeRTOS host/cross) — CI's job; do not run locally. IWYU is advisory even in CI, and is not part of any pre-push budget; `docs/local-checks.md` keeps an optional command for the release-cleanup sweep
- If CI surfaces a finding you missed, fix in another commit on the same branch rather than re-running every lane locally

Commits on the branch can be informal (WIP messages are fine). The PR title is
what matters — it becomes the permanent commit message on `main` on squash merge.

**Branch protection rules (configured on GitHub):**

- Direct pushes to `main` are blocked
- PRs require all status checks to pass before merging. Which lanes those are, what each
  one exercises, and the two qualifications on what "required" buys — the advisory
  `analyze-iwyu` lane, and why feeding `summary` does not make a lane blocking — are in
  [docs/ci.md](docs/ci.md). Read the list from GitHub, not from a copy:
  `gh api repos/cososo-ltd/solid-syslog/branches/main/protection --jq '.required_status_checks.contexts[]'`
- Squash merge only — other merge strategies are disabled
- Branches are deleted automatically after merge

---

## Issue / Epic Linking

A line like `Parent epic: #5` in an issue body is for human readers only — it does **not**
create a GitHub sub-issue relationship. The epic's sub-issue summary, the roll-up percentage,
and the "child issues" column on the project board are all driven by GitHub's native sub-issue
feature, which is only reachable via the GraphQL API.

When creating a new story under an epic, link it immediately after `gh issue create`:

```bash
# 1. Get the node IDs (epic and story).
gh api graphql -f query='
query {
  repository(owner: "cososo-ltd", name: "solid-syslog") {
    epic:  issue(number: <EPIC_NUM>)  { id }
    story: issue(number: <STORY_NUM>) { id }
  }
}'

# 2. Link the story as a sub-issue of the epic.
gh api graphql -f query='
mutation {
  addSubIssue(input: {issueId: "<EPIC_NODE_ID>", subIssueId: "<STORY_NODE_ID>"}) {
    subIssue { number }
  }
}'

# 3. Verify.
gh api graphql -f query='
query {
  repository(owner: "cososo-ltd", name: "solid-syslog") {
    issue(number: <EPIC_NUM>) {
      subIssuesSummary { total completed }
      subIssues(first: 50) { nodes { number title state } }
    }
  }
}'
```

Always prefer this GraphQL wiring over `gh issue develop` or textual `Parent epic:` lines —
those leave the epic's sub-issue list empty and the project board incomplete. If an audit
turns up orphan stories (body references an epic but the epic's `subIssues` list doesn't
include them), run `addSubIssue` retroactively; it's idempotent-safe on closed issues.

---

## Project Board Membership

The `SolidSyslog` project board (`gh project list --owner DavidCozens` → project 1) has a
`Status` single-select field with options **Todo**, **In Progress**, **Done**.

Project workflows keep status, but **not membership**. Opening a pull request that
links the issue moves it to `In Progress` and closing it sets `Done`, both unassisted.
Adding the story to the board is a manual step, and stays one. *Auto-add sub-issues to
project* fires when an issue **already on the board** gains a sub-issue, and no epic is
ever a board item here, so it has no parent to watch and cannot fire at all. That
automation and the convention below are mutually exclusive, which is why it reports
itself enabled and correctly configured while nothing reaches the board. Nothing that
has no parent belongs on the board anyway, so a chore or docs issue raised without an
epic stays off it.

Add a story with `addProjectV2ItemById`, then set its status — the mutations are
under **Adding to the board, and repairing it by hand** below, which is the routine
path rather than the exception. No automation can replace it. *Auto-add to project*
matches a filter rather than a parent, but it cannot reach this repository: the
project is owned by the `DavidCozens` user and the repository by the `cososo-ltd`
org, and the workflow offers only the project owner's own repositories. The board is
maintained by hand, deliberately.

Confirm any of that by reading the board rather than the workflow list — an automation
being enabled says nothing about which field it writes, and the API exposes each
workflow's name and enabled flag but not its action. Pass
`archivedStates: [ARCHIVED, NOT_ARCHIVED]` when you read: `projectV2.items` omits
archived items by default, so a board read without it is a partial one.

### Convention

- **Epics are never added to the project as items.** The board is grouped by the native
  *Parent issue* field — every story under the same epic forms a swimlane, and the
  swimlane header renders the epic's title automatically. Adding the epic itself as an
  item would make it appear a second time as an orphan row in the "no parent" lane, so
  don't do it.
- **Unstarted epic** → nothing on the board. No items, no swimlane. The swimlane only
  exists once at least one child story is on the board.
- **Started epic** → the swimlane appears the moment its first story is added to the
  board. There is no Status field for the epic itself (it isn't an item) — the epic's
  state is inferred visually from its stories' columns. `subIssuesSummary.percentCompleted`
  on the epic gives the same roll-up numerically.
- **All stories belonging to a started epic** → on the board as items, regardless of
  state. Closed → `Done`. Open and not yet begun → `Todo`. Working → `In Progress`.
- When the board fills up, Done stories are archived manually as needed — archival is a
  housekeeping step, not a status transition. Archived items stay on the project and still
  count in the epic's sub-issue roll-up.

### Adding to the board, and repairing it by hand

Adding a story is routine — the automation does not place items (see above). Correcting
a status is the rarer case, since the status workflows do fire.

```bash
# Project and Status field IDs (stable for this repo):
#   projectId   = PVT_kwHOAPhEnM4BTETq
#   statusField = PVTSSF_lAHOAPhEnM4BTETqzhAat7w
#   options     = Todo:f75ad846  In Progress:47fc9ee4  Done:98236657

# Read the board. `issue.projectItems` returns 0 here -- the project is user-owned and
# the repository org-owned -- so enumerate the project's items and paginate past 100.
# archivedStates is required: without it the archived items are silently missing.
gh api graphql --paginate -f query='
query($endCursor: String) {
  user(login: "DavidCozens") {
    projectV2(number: 1) {
      items(first: 100, after: $endCursor, archivedStates: [ARCHIVED, NOT_ARCHIVED]) {
        pageInfo { hasNextPage endCursor }
        nodes {
          id
          content { ... on Issue { number state } }
          fieldValueByName(name: "Status") {
            ... on ProjectV2ItemFieldSingleSelectValue { name }
          }
        }
      }
    }
  }
}'

# Add an issue to the board. contentId is the issue's node id, which the
# Issue / Epic Linking query above already returns. Returns the item id.
gh api graphql -f query='
mutation {
  addProjectV2ItemById(input: {
    projectId: "PVT_kwHOAPhEnM4BTETq",
    contentId: "<ISSUE_NODE_ID>"
  }) { item { id } }
}'

# Correct a status, using the item id the query above returns.
gh api graphql -f query='
mutation {
  updateProjectV2ItemFieldValue(input: {
    projectId: "PVT_kwHOAPhEnM4BTETq",
    itemId:    "<ITEM_ID>",
    fieldId:   "PVTSSF_lAHOAPhEnM4BTETqzhAat7w",
    value:     {singleSelectOptionId: "<OPTION_ID>"}
  }) { projectV2Item { id } }
}'
```

### Issue and story number format

Epic and story numbers in **issue titles and issue bodies** are zero-padded to two
digits so the board and issue lists sort in numeric order (GitHub sorts alphabetically
by title). Convention:

- Epics: `E00`, `E01`, …, `E20`, …, `E99`.
- Stories: `S<EE>.<NN>` — both parts always two digits. e.g. `S03.07`, `S13.09`.

This applies to:

- New issue titles (`gh issue create --title "S<EE>.<NN>: …"`).
- Cross-references inside issue bodies (epic story tables, "Parent epic", etc.).
- CLAUDE.md and memory files.

This does **not** apply to:

- Commit messages and branch names — historical commits use the unpadded form, and
  we don't rewrite history. Going forward both forms are acceptable, padded preferred
  for consistency with what the referenced issue will show. Readers treat `S3.7` and
  `S03.07` as equivalent; real linking is by issue number.
- Code, ADRs, or other repo docs — these reference story numbers only incidentally.

### Not every PR needs an issue

Chores and documentation can go straight to a branch and PR with no issue behind them.
That is the normal way to do small, self-evident work — the edits to this file are an
example — and the PR body is the record.

Stories are unchanged: work that needs acceptance criteria gets a story, and a story sits
under an epic. Raise an issue only when the work needs to be remembered rather than done
now — it is deferred, it is committed to a release, or it needs agreement before it
starts. A chore or docs issue raised that way needs no epic.

There is no catch-all epic. When a story has no feature or platform epic to sit under:

- **Two or more stories that share a purpose get an epic of their own**, however small,
  numbered as any other. Its stories then number, group and roll up as usual.
- **A genuine one-off is an unnumbered issue** titled in Conventional Commits form, as a
  chore is. Having no parent, it stays off the board, so it is outside the WIP limit's
  view; say so if it is being worked on.
- **A question that needs agreement before it is a story** is an unnumbered issue too,
  phrased as the question.

### New-story checklist

For every new story:

1. `gh issue create --title "S<EE>.<NN>: …" --label story` — creates the issue.
   Pad both the epic and story numbers to two digits.
2. `addSubIssue` it under the parent epic (see **Issue / Epic Linking** above). The
   Parent-issue link is what groups the story into the correct swimlane.

3. Add it to the board with `addProjectV2ItemById` and set `Status` to `Todo` — see
   **Adding to the board, and repairing it by hand** below. The sub-issue link groups
   it into the right swimlane; it does not put it on the board.

Do **not** add the parent epic — it is not an item.

### Work-in-progress limit

`In Progress` holds at most two items — typically one functional story and one BDD
story. A linked pull request is what moves a story there, so this is in practice a limit
on open PRs: **check the count before opening one that would make it three, and say so.**
The limit is only worth having if someone is watching it, and the board does not enforce
it.

### When closing a story

A merged PR that closes the story sets `Done` for you.

Epics don't have a Status field on the board (they aren't items). When every child
story is Done, the swimlane naturally becomes all-Done; the epic issue itself should
also be closed on GitHub. Check `subIssuesSummary.percentCompleted` on the epic if you
need a numeric roll-up.

---

## Milestones

Milestones carry the release axis. Epics answer *what kind of work is this*, the
board answers *what is being worked on now*, and the milestone answers *which
release does this ship in*.

### Which issues get one

**Assign the milestone to the finest-grained committed unit that exists.**

- An epic with no stories yet carries the milestone itself. Stories are only
  written when work is prioritised, so for a committed but unelaborated epic the
  epic is the only thing that can represent the commitment.
- Once the epic is elaborated, its stories take the milestone and it comes off the
  epic, so nothing is counted twice.

This mirrors the board, where the swimlane appears when the first story does.

An issue with no milestone is uncommitted. `no:milestone` is the backlog view;
there is deliberately no `Future` or `Backlog` milestone, because that would be a
second way to say the same thing. Epics raised to gauge interest — the platform
epics — stay unmilestoned while they are unstarted, since "no commitment" is what
makes their 👍 vote signal meaningful. Starting one is the commitment: its
stories are written, and they carry the milestone like any other.

### Closed work is backfilled

The progress bar is read as *how far through the release are we*, not *how much
raw work is left*, so completed work is assigned to the release it shipped in.
265 completed stories and chores were backfilled into `0.1.0` on 2026-08-04. Do
not strip them out.

Excluded from backfill:

- Issues closed as `NOT_PLANNED` — they were not delivered.
- Epics whose stories already carry the milestone — that would double count.

`CHANGELOG.md` is the authoritative record of what changed between releases --
[docs/release-process.md](docs/release-process.md) states what goes in it. The
milestone is a progress view, not a competing record.

### Due dates

Set a due date only where an external commitment exists, and set it to the
commitment rather than the internal estimate. `0.1.0` is due 2026-08-31 and
`1.0.0` 2027-01-22 because both dates are stated publicly on the website;
shipping earlier is the intent. Nothing goes red for a date we set for ourselves.

### What each release milestone means

`0.1.0` is the first public release: production quality and thoroughly tested,
on a limited set of platforms. Beta describes the breadth of platform coverage
and the absence of field integration so far, not the maturity of the code. The
public API is believed stable, and the reservation to change it is exactly that —
a reservation, exercised only if integration feedback shows a problem. Do not
write it up as though instability were expected.

`1.0.0` is the commitment that the public API is stable; after it, a breaking
change, as [docs/release-process.md](docs/release-process.md#what-is-a-breaking-change)
defines one, costs a major version. It is not a feature bucket: platform support and
feedback-driven work belong to the 0.x releases in between, each milestoned as it
is planned. `1.0.0` admits only what must be settled before the commitment
itself — API review, and any breaking change beta feedback shows is needed.

---

## Commit Messages

All commit messages must follow [Conventional Commits](https://www.conventionalcommits.org/) format.
This drives automated changelog generation and release versioning via release-please.

```text
<type>[!]: <description>

[optional body]
```

| Type | Use for |
|---|---|
| `feat` | New functionality |
| `fix` | Bug fix |
| `ci` | CI/build/tooling changes |
| `refactor` | Code restructuring without behaviour change |
| `chore` | Maintenance (e.g. container image bump) |
| `docs` | Documentation only |

Append `!` for breaking changes: `feat!: remove the block store's discard-failed error code`. What counts as one is
defined once, in
[docs/release-process.md](docs/release-process.md#what-is-a-breaking-change).

PR titles must also follow this format — on squash merge the PR title becomes the commit message.

---

## TDD Discipline

Follow Uncle Bob's Three Rules of TDD strictly — **red/green/refactor in strict order**:

- **Red**: write the simplest failing test. Use inline literal values — do not introduce named constants
  or helpers at this step. Compilation failures count as failures.
- **Green**: write the minimum production code to pass the test. Hard-coded values are correct here.
- **Refactor**: while green, extract named constants, helpers, and DRY improvements. This is the right
  time to introduce `TEST_*` constants, field index constants, and test helpers.

### Test Defaults Pattern

For walking skeleton stories, use hard-coded "test default" values that are obviously fake
(e.g. `TestHost`, `42`, the RFC 5424 publication date `2009-03-23T00:00:00.000Z`). Name them `TEST_*`.
These are baked into production code initially; later stories drive real values in via config injection.

Named constants and test helpers emerge through the refactor step — never introduced upfront.

### Three Laws

1. You may not write production code unless it is to make a failing unit test pass.
2. You may not write more of a unit test than is sufficient to fail — compilation failures are failures.
3. You may not write more production code than is sufficient to pass the one failing unit test.

Refactoring must follow SOLID and DRY principles:

- **Single Responsibility** — one reason to change per module/class
- **Open/Closed** — open for extension, closed for modification
- **Liskov Substitution** — subtypes must be substitutable for their base types
- **Interface Segregation** — prefer narrow, focused interfaces
- **Dependency Inversion** — depend on abstractions, not concretions
- **DRY** — every piece of knowledge has a single, authoritative representation

The target is 100% line, branch and MC/DC coverage. The CI gate is 99% on each — if any drops below that, the build fails.
If 100% is proving difficult to achieve, the first response should be to reconsider the design, not lower the bar.
In practice, following TDD strictly means 100% is the natural outcome. Exceptions exist but are rare; if you find
yourself needing one, discuss the design first.

### BDD is acceptance, not a trailing story

Where an epic adds a feature or a platform, its BDD scenarios are how that epic is
accepted — they are not a separate story bolted on at the end. Plan the scenario with the
work, and expect it to pass before the work reaches `main`. Unit tests prove the code does
what we said; the BDD scenario proves the library still does what a user needs.

Documentation, website and release-process work has no BDD dimension — CI green is the
bar there. That is the current phase, so the rule above is dormant rather than repealed;
it applies again the moment a feature or platform epic starts.

Merging is the maintainer's decision, not a state a check can declare.

### A target CI cannot reach is accepted by a checklist

Some platforms run only where a licensed toolchain or a particular machine is, so no CI
lane can build or run them. Such a platform is accepted by a **target checklist** instead:
a fixed list of steps run by hand, outside CI, against the commit under review.

- The checklist lives with the target, in its `Bdd/Targets/<Target>/README.md`, or with
  the board in `Bdd/Targets/Boards/<Board>/README.md` where it is a board that CI cannot
  reach. One list per platform, not one per story.
- Every story PR that touches the platform records the run: the commit, each step as pass
  or fail, and anything that did not pass. A step that was not run is recorded as not run,
  never as passed.
- Where a checklist says which of its images and steps a change calls for, a pull request
  runs those and no more. A run of what the change cannot reach costs hours and is
  evidence of nothing. The release pull request runs the whole list.
- CI still gates everything it can reach: host builds, unit tests against the platform's
  fakes, and static analysis. The checklist covers only what CI cannot reach.

Where the target can run the BDD scenarios, the checklist's run of them is that
evidence: the commit, and the scenarios passed, failed and skipped by its tag filter.

---

## CMake Presets

Every non-hidden configure preset `CMakePresets.json` declares.
[docs/builds.md](docs/builds.md) is the catalogue with the commands.

| Preset | Purpose |
|---|---|
| `debug` | Standard debug build — primary development preset |
| `clang-debug` | Clang build — portability check against GCC |
| `sanitize` | ASan + UBSan — CI's job, not part of the pre-push budget |
| `coverage` | Clang source-based coverage with MC/DC, reported by llvm-cov and genhtml — 100% is the target; CI gates at 99% on lines, branches and MC/DC |
| `tidy` | clang-tidy — all warnings treated as errors |
| `cppcheck` | cppcheck static analysis |
| `iwyu` | include-what-you-use — advisory, not a pre-push gate |
| `c99` | Core alone at strict `-std=c99`, proving the conformance claim |
| `c99-platforms` | The POSIX and OpenSSL packs at C99, as a drift check |
| `tunable-override-debug` | Builds against a user tunables header, and the Linux BDD target |
| `tunable-override-wolfssl` | The same, with the Linux BDD target over the wolfSSL pack instead of OpenSSL |
| `msvc-debug` | MSVC build — Windows portability check (requires vcpkg) |
| `msvc-tunable-override` | The same override mechanism, and the Windows BDD target |
| `freertos-cross` | ARM Cortex-M3 cross-build of the FreeRTOS-Plus-TCP BDD target |
| `freertos-cross-lwip` | The same, over the lwIP Raw API with ChaN FatFs |
| `freertos-cross-lwip-dualstack` | The same target with lwIP built for IPv4 and IPv6, so it reaches a collector over either |
| `cmsis-cross-lwip` | The same, over CMSIS-RTOS2, the lwIP Sockets API and LittleFS |
| `cmsis-cross-lwip-dualstack` | The same target wired to reach a collector over IPv4 or IPv6, with lwIP built for both |
| `cmsis-cross-lwip-wolfssl` | The same target over the wolfSSL pack, with wolfSSL built from source |
| `cmsis-cross-lwip-norflash` | The same target over Mbed TLS, with its block store directly on a simulated SPI NOR flash and no filesystem |
| `nucleo-f767zi-lwip` | ARM Cortex-M7 cross-build of the FreeRTOS + lwIP Raw BDD target for the NUCLEO-F767ZI |
| `nucleo-f767zi-lwip-dualstack` | The same target with lwIP built for IPv4 and IPv6, for the board checklist's IPv6 step |
| `nucleo-f767zi-cmsis-lwip` | ARM Cortex-M7 cross-build of the CMSIS-RTOS2 + lwIP Sockets BDD target for the NUCLEO-F767ZI |
| `nucleo-f767zi-cmsis-lwip-dualstack` | The same target wired to reach a collector over IPv4 or IPv6, with lwIP built for both |
| `nucleo-f767zi-cmsis-lwip-norflash` | The same target, with its block store directly on the board's SPI NOR flash and no filesystem |
| `nucleo-f767zi-plustcp` | ARM Cortex-M7 cross-build of the FreeRTOS-Plus-TCP BDD target for the NUCLEO-F767ZI |
| `nucleo-f767zi-bringup` | ARM Cortex-M7 cross-build of the NUCLEO-F767ZI bring-up firmware, with no SolidSyslog in it |
| `release` | Release build — optimisations enabled, no instrumentation |

Build and test: `cmake --preset <name> && cmake --build --preset <name> --target junit`
Coverage report: `cmake --preset coverage && cmake --build --preset coverage --target coverage`

`junit` exists only where `Tests/` is configured, which the C99 presets switch off
and the cross presets exclude by cross-compiling. Those take a plain build, or
their own BDD target — [docs/builds.md](docs/builds.md) gives each one's command.

---

## Project Structure

```text
Core/Interface/     — Public headers of the core library. No implementation. This is the API boundary.
Core/Source/        — Core library implementation. Compiled into a static library.
Platform/           — Platform-specific code — one subfolder per platform pack, each with its own Interface/ and Source/. docs/platforms/index.md lists them.
Tests/              — CppUTest unit tests. Never link production code directly; always via the library.
Tests/Support/      — Shared test-support library: fakes for the platform and vendor seams (socket, clock, config lock, error handler, OpenSSL, Mbed TLS, wolfSSL, Winsock, and the CmsisRtosFakes / FatFsFakes / FreeRtosFakes / LittleFsFakes / LwipFakes / LwipSocketFakes / PlusFatFakes / VxWorks64Fakes / ZephyrFakes subtrees), plus SafeString and the syslog field parser. Linked by test executables only, never by the production library.
Tests/Bdd/Targets/  — BDD target code unit tests (BddTargetTests executable).
Bdd/                — BDD test infrastructure: Gherkin features, step definitions, syslog-ng config.
Bdd/Targets/        — One BDD-driven binary per target configuration, over a shared Common. Not pedagogical examples. docs/bdd.md holds the set.
Bdd/Targets/Boards/ — What a cross BDD target takes from the board it runs on, one directory per board, behind the BddTargetBoard*.h seam in Common. Boards/Board.cmake states the contract.
zephyr/             — The Zephyr module: module.yml, the Kconfig, and the CMake that builds Core and the Zephyr pack inside a Zephyr application's build.
ci/                 — CI-specific files (e.g. docker-compose.bdd.yml).
docs/               — Project documentation.
```

### Support tiers

Not all directories carry the same review rigour or long-term support commitment.

| Tier | Scope | Directories |
|---|---|---|
| 1 | Full support, highest review bar, stable API | `Core/Interface/`, `Core/Source/` |
| 2 | Supported, stable API; each pack's upstream floor moves per `SUPPORT.md` | `Platform/*/` |
| 3 | Best-effort BDD targets | `Bdd/Targets/` |
| — | Out of scope for support | `Tests/`, `Bdd/`, `docs/`, `ci/`, `.github/`, `.devcontainer/`, build tooling |

The separation between `Core/Interface/` and `Core/Source/` is deliberate — it enforces the dependency inversion
boundary that makes the code testable and portable to embedded targets.

### Public header audiences (Interface Segregation)

Public headers are split by audience — each user includes only what they need. Code that
only logs events never sees allocators, senders, buffers, or config structs; the setup
code that wires an instance does, and includes only the headers for the pieces it wires.
Core headers live under `Core/Interface/`; each platform pack puts its own under
`Platform/<Pack>/Interface/`.

**Each header's `@file` brief is the authoritative description of what it provides and
why.** Read the header rather than a copy of it. For the wider map:

- `docs/roles/index.md` — the roles, each with its vtable contract and the backends
  that realise it.
- `docs/platforms/<slug>/index.md` — what each platform supplies.
- `docs/api-reference/` plus the generated Doxygen indexes (`docs/api/files.md`,
  `annotated.md`, `functions.md`, `macros.md`) — every header and symbol.

What application and setup code actually includes:

| Header | Audience |
|---|---|
| `SolidSyslog.h` | Application code that logs events — `SolidSyslog_Log`, `SolidSyslog_LogWithSd`, `SolidSyslog_Service`. Most application code needs nothing else |
| `SolidSyslogChannel.h` | Application code that logs from where the logger cannot be reached, such as a thread in user mode - `SolidSyslogChannel_Log`, `SolidSyslogChannel_LogWithSd` |
| `SolidSyslogConfig.h` | System setup — `SolidSyslogConfig`, `SolidSyslog_Create`, `SolidSyslog_Destroy` |
| `SolidSyslogPrival.h` | Facility and severity enums |
| `SolidSyslogTimestamp.h` | Timestamp struct and the clock callback |
| `SolidSyslogEndpoint.h`, `SolidSyslogEndpointHost.h` | Setup code supplying the destination host and port |
| `SolidSyslogTransport.h` | Transport selection and the default port constants |
| `SolidSyslogDiscardPolicy.h` | Setup code choosing what a full store does with a record that does not fit |
| `SolidSyslogError.h`, `SolidSyslogErrorCategory.h` | Installing an error handler; the portable category axis |
| `SolidSyslogConfigLock.h` | Setup on targets where pool slot walks can race across tasks or cores |
| `SolidSyslogSdElement.h`, `SolidSyslogSdValue.h` | Authors of custom structured data |
| `SolidSyslogHeaderField.h`, `SolidSyslogHeaderFieldFunction.h` | Callbacks writing HOSTNAME / APP-NAME / PROCID |

Everything else follows one of four naming patterns, so it can be found rather than listed:

| Pattern | Holds |
|---|---|
| `SolidSyslog<Role>.h` | The role's public call surface, e.g. `SolidSyslogSender_Send` |
| `SolidSyslog<Role>Definition.h` | The vtable an implementor fills — the extension point |
| `SolidSyslogNull<Role>.h` | The role's Null object, returned on bad config and on pool exhaustion. StructuredData's is `SolidSyslogNullSd.h` |
| `SolidSyslog<Class>Errors.h` | `enum SolidSyslog<Class>Errors` plus `extern const struct SolidSyslogErrorSource SolidSyslog<Class>ErrorSource`, for handlers matching on source identity |

Two invariants hold across every role and are worth knowing without looking anything up:
every role has a Null fallback, so an unfilled slot degrades safely rather than dangling at
link time; and every stateful Created class lives in a static pool whose exhaustion resolves
to that Null sibling — see **Pool Allocation (E11)** below.

---

## Naming Conventions

`docs/NAMING.md` is the source of truth - a naming scheme keyed by linkage
and scope, built around MISRA C:2012 rules 5.1-5.9 and their recorded
deviations, with clang-tidy enforcing shape and cppcheck-misra enforcing
uniqueness. Read it before adding any new
public identifier.

One-line summary: public C functions `SolidSyslogClass_Function`, public
types `SolidSyslogClass`, public macros `SOLIDSYSLOG_SCREAMING_SNAKE`,
file-scope statics `Class_Function` / `CLASS_SCREAMING_SNAKE`,
struct members `PascalCase` (data + vtable function-pointer alike),
locals/parameters `lowerCamelCase`, files `PascalCase.c`. No
Hungarian notation. No member-variable prefixes. No `typedef struct`
for project-owned struct types.

Deliberate deviations from the MISRA rule set are recorded in
`docs/misra-deviations.md`.

---

## Code Style

- Formatting is enforced by clang-format. Run format-on-save or `clang-format -i` before committing.
  CI will reject unformatted code.
- clang-tidy checks are configured in `.clang-tidy`. All warnings are errors.
- All compiler warnings are errors (`-Werror`). Do not suppress warnings without strong justification.
- cppcheck runs with `--error-exitcode=1`. Inline suppressions (`// cppcheck-suppress`) must include
  a comment explaining why.

### Integer types in the public API

A public signature - every header under `Core/Interface/` and `Platform/*/Interface/` -
takes its integers from `<stdint.h>`, so a value's range does not depend on the target's
ABI. `int`, `long` and `short`, signed or unsigned, do not appear. `size_t` stays for
sizes, lengths and counts of things in memory, and `bool` stays; both are standard C99
with a meaning no ABI changes. The one exception is a type a vendor API imposes, passed
through as it stands, and its doc comment says so.

### Acting on review findings

A finding from any reviewer - CodeRabbit, CI, a person - is declined on exactly
two grounds, and neither of them is that something else in the tree does the
same thing.

- **It is factually wrong.** Check before deciding; the reviewer may not have
  read the file that settles it.
- **Its premise does not apply here.** `Bdd/` is the test harness running on
  emulated media, so a finding hardening against a real-media failure mode has
  nothing to bite on.

Anything else - a genuine fault, or a violation of a standard this repository
documents - **is fixed in our code now.** Where a sibling platform shares it,
raise an issue naming that platform; do not leave ours wrong for company, and do
not park our own fix inside a sweep of the whole platform. A sweep is how a
known defect becomes nobody's job.

Two distinctions worth holding on to, because they are where the judgement
actually is:

- **A documented standard is not the same as a reviewer's preference.** If
  `docs/NAMING.md`, `.clang-tidy`, `.clang-format` or MISRA requires it, it
  binds. If the whole tree does the opposite uniformly and nothing requires the
  change, adopting it in one file creates the inconsistency rather than curing
  one - say so, and make it a decision taken once for everywhere or not at all.
- **A convention already ruled on is not rot.** Some tree-wide idioms have been
  examined and deliberately kept; the pool-test create/destroy fixture is one.
  Check before treating a widespread pattern as a defect.

### Characters in source

Write what a UK keyboard types. In `.c`, `.h` and `.cpp` — comments included — that
means `-` and not an em or en dash, `...` and not an ellipsis, `->` and not an arrow,
and the ASCII spelling of a symbol: `<=`, `+/-`, `x`, `||`, "sum of". A continuation
ellipsis takes no leading comma: `first, second...`, not `first, second, ...`.

Three exceptions stand, each authorised rather than assumed:

- `µ` in a unit. It reads better as itself and is not ambiguous. An RFC citation
  writes "section", as in `RFC 5424 section 6.2.3.1`.
- A character that *is* the subject of its comment. The UTF-8 tests name U+00E9, the
  euro sign and an emoji to explain the byte sequences they encode; replacing them
  would delete the point.
- String literals were left alone in the sweep that established this. Seven carry an
  em dash and are runtime or test output, where the character is data rather than
  typography.

**Anything else non-ASCII: ask.** Do not quietly pick a typographic character, and do
not quietly rewrite a sentence to avoid one — either way the decision goes unrecorded.

Documentation under `docs/` follows the same rule: write `-`, not an em or en dash.
One exception is worth knowing because the mechanical fix is wrong. A dash that a
hard wrap has left at the **start** of a line stays an em dash - a hyphen there is a
Markdown list marker, and converting it silently turns a sentence into a bullet.
Rewrap the paragraph or leave the character.

`docs/` is converted throughout. What remains is inside fenced blocks quoting
tool output verbatim, which is data rather than typography. A heading's
dash is part of its anchor: changing one changes the slug, so update every link to it.

### MISRA-load-bearing `.clang-format` settings

Two settings in `.clang-format` are not merely stylistic — they enforce MISRA C:2012 rules at
format-on-save:

- **`InsertBraces: true`** combined with `AllowShortIfStatementsOnASingleLine: Never`,
  `AllowShortLoopsOnASingleLine: false`, `AllowShortFunctionsOnASingleLine: None`, and
  `AllowShortBlocksOnASingleLine: Never` — formatter-side enforcement of **MISRA 15.6**,
  which is why every `if`, `else`, `for` and `while` body in this project is braced.
  clang-format rewrites your code to add the braces if they are missing, and the
  `AllowShort*` settings stop them being collapsed back onto a single line.
- **`RemoveParentheses: Leave`** — keeps the project **MISRA 12.1 safe**. The advisory rule
  prefers explicit precedence parentheses; flipping this to `MultipleParentheses` would let
  clang-format strip them.

Do not change either group of settings without understanding the MISRA consequence.
See `docs/misra-deviations.md` for the project's stance on MISRA conformance.

---

## Documentation

Three rules, and they matter more than anything about wording. A wrong claim
costs one edit to fix; a wrong claim that has been copied costs an audit of
every page to find, and the copies rot silently because nothing checks them.

### Verify before asserting

Every statement about what the code does is read out of the code, not inferred
from a name, a neighbouring document, or something written earlier in the same
session. This is absolute for **failure modes**: before writing that something
fails, degrades, is silent, or is not reported, open the function and confirm
it. Claims that an error is *not* reported are the ones most often wrong, and
the most damaging, because they push an integrator into defending against a
problem that does not exist.

A document that is already in the repository is not evidence. It may be the
thing that is wrong.

### One claim, one place

Every fact has exactly one home. Everywhere else links to it, or omits it.

| The fact | Its home |
|---|---|
| What a config field or parameter means, including its edge values | the doc comment on that field |
| What a role's contract requires | that role's `SolidSyslog<Role>Definition.h` |
| What a platform ships, needs, guarantees, and leaves to the integrator | that platform's page under `docs/platforms/<slug>/` |
| How to wire a platform, and what will catch you out | that platform's `setup.md` |
| What Core does | the Core headers; `docs/core/index.md` curates and links them |
| How to get it building | `docs/build-integration.md` |

Writing the same sentence on a second page is the signal that it belongs on
neither — find its home, put it there once, and link. Do not restate a fact to
make a page self-contained: self-contained pages are how a set of documents
drifts out of agreement with itself.

This applies with particular force to the compliance guides, which attract
detail they should not hold. `docs/iec62443.md` is a quick reference that
reassures a developer or a security officer that the library can meet their
needs. It is **not** an audit artefact, and it is not a place to gather role
behaviour, platform behaviour, or catalogues of failure modes.

### A platform page never describes another platform

Naming a second platform to contrast behaviour, or to say where a capability
comes from, couples the two: the eleventh platform then has to be added to ten
pages. State this platform's own behaviour completely, and point at the
capability matrix in `docs/platforms/index.md` for who fills what.

### Link the record, not the source

A documentation page does not send the reader into the source tree. Where a
symbol has a generated API page, link that; otherwise name the file in code font
and leave it there. The page's job is to say what the library does, not to show
where it is implemented.

An issue or pull request is linked while its work is outstanding, and only then.
A reader who has just been told that a platform diverges from a contract wants
to see whether that is still true, so an open issue earns its link. When the
issue closes, read the prose against the code before deleting either: a fixed
divergence takes the prose and the link out together, and the page says what the
library does now — but an issue closed as not planned leaves the divergence
standing, so only the link goes and the prose stays, no longer promising a fix.

This applies to source comments with more force than to documentation. Neither
is a place to keep history: `feedback from PR #407`, `found during S08.03
(#290)`, `raised under S10.06` all describe how the code came to be, which the
git history already holds. A comment or a page that names a closed issue is a
defect to fix on the next touch. External references — an upstream project's
issue or pull request — are citations rather than history, and stay.

One document is exempt. `docs/misra-deviations.md` records, per deviation, when
and under what review it was accepted; that provenance is part of the record
rather than history about how the code came to be. Its story and issue
references stay, and `scripts/check_issue_links.py` skips the file.

The repository-root documents are outside this rule rather than an exception to
it. `README.md`, `SECURITY.md`, `SUPPORT.md` and `LICENSE.md` are read on GitHub
as well as published into the site by `hooks/root_pages.py`, so their links stay
repo-relative; `hooks/source_links.py` rewrites whatever escapes `docs/` to a
canonical URL at build time. A link from one of them to a root document the site
does not publish (`CONTRIBUTING.md`, say) is rendered as plain text by
`root_pages.py`, deliberately, rather than sent to the host.

Pointing the other way, **a page under `docs/` links a root document by its
repo-relative path**, counted from that page's own directory — `../LICENSE.md`
from `docs/`, `../../LICENSE.md` from `docs/security/` — exactly as it links any
other file outside `docs/`, and never at the site path `license.md`. Where that
document is one `root_pages.py` publishes, `source_links.py` re-aims the link at
its published page instead of
sending it out to the repository host; sending a reader away for the licence or
the security policy is the very thing publishing it exists to prevent. So the
source form is the one that works on GitHub and in a clone, and the site resolves
it internally. Do not hand-write the site path: it exists only at build time, so
it is dead in every other rendering. The `PUBLISHED` map in `root_pages.py` decides
which documents get this — one that is not published (`CONTRIBUTING.md`,
`CODE_OF_CONDUCT.md`) is rewritten to the host like any other source file.

---

## Design Patterns

These patterns are re-affirmed each time we do a code-hygiene pass. New
code should follow them; reviewers should call out drift.

### Production code (Tier 1, `Core/Source/`)

- **Single return per function.** MISRA-leaning. If the natural shape has an
  early return, restructure with a result local and an `if` wrapper. See
  `SolidSyslogBlockSequence.c::ScanForExistingBlocks` for the pattern.
- **Intent-naming static-inline predicates.** When a composite condition is
  inlined into an `if` or a `return`, extract a `static inline bool IsXxx(...)`
  helper. The helper's *name* is the documentation. Examples:
  `BlockSequence_IsAboveThreshold`, `FileBlockDevice_IsHandleAlreadyOpenOnBlock`,
  `FileBlockDevice_IsValidBlockIndex`, `BlockSequence_BlockIsFull`,
  `BlockSequence_StoreIsFull`. The cost (one extra named function) is the
  benefit (the reader doesn't have to decode the boolean).
- **One thing at one level of abstraction.** Functions read top-down.
  `<Class>_Create` first, `<Class>_Destroy` second, public functions in API order, helpers
  defined immediately beneath their first caller. See **Function Ordering**
  below.
- **Bracket compound boolean conditions when mixing `||` with arithmetic /
  comparison operators.** Plain `&&` between bool-typed operands needs no extra
  parens — readability wins over MISRA pedantry there.
- **No null-pointer checks where the type's null object exists.** Use
  `SolidSyslogNullSecurityPolicy`, `SolidSyslogNullStore` rather than
  `if (policy != NULL) policy->Compute(...)`.
- **Caller-supplied arrays are checked once, at the boundary they cross.** The
  rule above covers a pointer the library can substitute a Null object for; an
  array the caller hands in with a count is the case it cannot. Check the
  pairing (a count with no array behind it) and the elements (a hole in an
  otherwise valid array) at `Create`, where the class holds the config and can
  report and return its Null object - `SolidSyslogSwitchingSender_Create`
  walks `Senders`, and the credentials backends call
  `SolidSyslogTlsFingerprint_ListIsPresent`. Where the array does not reach a
  `Create` - it arrives through a vtable, a callback, or a public entry point
  an integrator's backend can call directly - check at that boundary instead,
  as `SolidSyslog_LogWithSd` and `SolidSyslogTlsFingerprint_InspectList` do.
  The one exception is an array whose holes are legitimate: structured data
  checks only the pairing, at `Create` and at `LogWithSd`, and the SD walk
  skips a NULL element in either array because a per-message array is built
  at the call site where an absent SD is naturally NULL. That skip carries a
  comment saying so. Whichever shape applies, the check lives in one place;
  a walk that assumes it was done does not repeat it.

### Test code

- **TEST_BASE / TEST_GROUP_BASE for shared fixture.** When multiple TEST_GROUPs
  in one file declare the same storage / file / device variables and the same
  setup/teardown, lift the boilerplate into a `TEST_BASE` and derive each group
  via `TEST_GROUP_BASE`. Test bodies still reference fixture members by their
  bare names — they're inherited. See `BlockDeviceTestBase` in
  `SolidSyslogBlockStoreTest.cpp`.
- **`CHECK_*` macros for repeated assertion shapes.** When the same buf+memcmp
  or several-line assertion repeats across tests, wrap it in a macro that
  *names* the intent. The macro must be a macro (not a function) so test
  failures report the caller's `__FILE__`/`__LINE__`. A multi-statement body
  is a plain compound `{ ... }`; a single-statement body is just the bare
  expression. Do **not** use the `do { ... } while (0)` wrapper: its only job
  is to stop a multi-statement macro's tail escaping an unbraced `if`/`else`,
  and `.clang-format`'s `InsertBraces: true` (our MISRA 15.6 enforcement)
  already braces every conditional body before the macro expands, so the
  wrapper is dead weight — and `cppcoreguidelines-avoid-do-while` (kept on for
  `Tests/`) now rejects it. No `NOLINT` is needed: `Tests/.clang-tidy`
  disables `cppcoreguidelines-macro-usage` directory-wide, so a `CHECK_*` macro
  needs no per-site suppression. Examples: `CHECK_PRIVAL` (single-statement,
  bare expression) in `SolidSyslogMessageFormatterTest.cpp`,
  `CHECK_BLOCK_CONTAINS` (declares a local, so keeps its `{ ... }` block) in
  `SolidSyslogFileBlockDeviceTest.cpp`.
- **A group's tests sit together.** Once another group's `TEST` has followed, a
  group does not resume later in the file. CppUTest writes one JUnit file per
  group each time a run of its tests ends, so a resumed group overwrites its own
  earlier results: the tests run and gate, but vanish from the test report.
  `scripts/check_test_groups.py` enforces it in the `analyze-format` lane.
- **DRY the setup, DRY the asserts, keep the test body small.** Each `TEST(...)`
  body should read as a sentence: arrange → act → assert. If three lines of
  setup repeat in five tests, the setup belongs in `setup()` or a TEST_GROUP
  helper; if the same assertion shape repeats, make a `CHECK_*` macro.

---

## Callback Conventions

The library is migrating callbacks toward a `void* context` parameter. The migration is
**opportunistic per-class** — not a sweep — so a callback that has not got one keeps its
current shape until the class that owns it is next touched. The public headers say which
those are; a list here would only go stale.

**For new callbacks:**

- The function pointer takes a `void* context` parameter.
- The config struct exposes a paired context field. When several callbacks form a logical
  feature, share one context field (e.g. `thresholdContext` shared between the threshold
  function and the threshold-crossed callback).
- Treat the context as opaque from the integrator's side — the library passes it through unchanged.

**For existing callbacks:**

- Migrate at the same time as a refactor or significant modification of the owning class,
  never in a sweep PR of its own — the way the store's threshold callbacks gained their
  shared context inside the FileStore split.

## Pool Allocation (E11)

Every stateful Created class lives in a library-internal static pool of N slots, sized by a
`SOLIDSYSLOG_<CLASS>_POOL_SIZE` tunable in `Core/Interface/SolidSyslogTunablesDefaults.h`. The
public `<Class>_Create` takes whatever that class needs — a config struct, a short argument list,
or `void` — and returns an opaque handle (a pointer into the pool); `<Class>_Destroy` takes the
handle and releases the slot. Pool semantics:

Platform- and vendor-selected classes (TCP stream, datagram, resolver, mutex, file,
atomic counter, TLS stream, HMAC policy) share a **role-named** tunable rather than one
name per implementation — `SOLIDSYSLOG_TCP_STREAM_POOL_SIZE`, not a per-platform
`SOLIDSYSLOG_POSIX_TCP_STREAM_*` name. Each implementation keeps its own pool of that
size, so the integrator tunes the role rather than the implementation. See
`docs/NAMING.md`, *Pool-size tunables are named by role, not platform*, for the rule
and what it means when a build links two implementations of one role.

- **No `malloc`.** Pools are file-scope `static` arrays. Integrators on bare-metal /
  FreeRTOS-static-allocation / DO-178C-style targets get the same code path as hosted targets.
- **Pool exhaustion** falls back to a shared null sibling — `SolidSyslogNullSender`,
  `SolidSyslogNullBuffer`, `SolidSyslogNullStore`, etc. — whose vtable methods are safe no-ops.
  Caller code keeps running; the integrator sees `SolidSyslog_Error(ERR, ...)` at the
  exhaustion site if a handler is installed.
- **Slot-walk synchronisation.** Every pool's Create / Destroy wraps its slot probe in the
  `SolidSyslog_LockConfig` / `SolidSyslog_UnlockConfig` injection pair. Single-task targets get the
  no-op default. Cleanup runs inside the lock, so a multi-task target must install one that
  tolerates blocking and is not a SolidSyslog Mutex; `SolidSyslogConfigLock.h` states the contract.
- **Shared helper.** `Core/Source/SolidSyslogPoolAllocator.{h,c}` (TU-internal) owns the
  three-operation contract (`AcquireFirstFree`, `FreeIfInUse`, `IndexIsValid`) every
  pool class reuses. No class re-implements the slot walk.

**Caller-supplied storage** never holds an instance — every stateful class is a pool slot.
What a caller can still supply is memory only the caller can size or the instance does
not own. `SolidSyslogCircularBuffer_Create` takes the backing ring
(`SOLIDSYSLOG_CIRCULAR_BUFFER_RING_BYTES(maxMessages)`) plus a mutex, both of which must
outlive the buffer, while the buffer's own instance stays in the pool; its discard-policy
pair is injected function and context, not storage.
`SolidSyslogCmsisRtosMutex_Create` takes the RTOS mutex control block and its size,
because CMSIS-RTOS2 leaves that size to the implementation and only the integrator can
know it. In both the class's own instance is still a pool slot. Library-internally
`SolidSyslogFormatter` is a transient stack-built builder whose payload size is per-call
(`SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(n)`); it lives in `Core/Source/`, so integrators never
see it. The Formatter shape is documented under deviation D.002 in `docs/misra-deviations.md`.

**Internal sub-components** of pool-allocated classes (e.g. `RecordStore` and
`BlockSequence` inside `BlockStore`) live in sibling pools sized off the parent's
tunable. Their types stay in `Core/Source/` and never appear in public headers, so
integrator and example code physically cannot reach them. One public class shares a
tunable the same way: `SolidSyslogSharedScratch` is sized by `SOLIDSYSLOG_POOL_SIZE`,
one per logger the build can hold, because a count of its own would only ever be set
to that one. Its header says so.

---

## Function Ordering

Within a source file, functions are ordered top-down so the reader sees the lifecycle and public API
first, then drills into helpers as they appear:

1. `<Class>_Create` function first.
2. `<Class>_Destroy` function second.
3. Other public functions after, in whatever order reads naturally (often call order).
4. Helper functions are **forward-declared** at the top of the file (after constants/types, before
   the first definition), usually `static inline`, and **defined immediately beneath the function
   that first calls them**. If a second public function also calls that helper, the helper stays
   where it was — with its first caller.

This puts "what the file does" at the top, and every helper next to its nearest use. Forward
declarations are the price paid to keep that top-down reading order.

---

## Container Images

See [`docs/containers.md`](docs/containers.md) for the full image reference, Docker Compose setup,
and switching procedure.

Images are referenced by digest (`@sha256:…`) in `.github/workflows/ci.yml`,
`.github/workflows/docs-bundle.yml`, `.github/workflows/lint-workflows.yml`,
`.devcontainer/docker-compose.yml` and `ci/docker-compose.bdd.yml` alike. A
`sha-<short>` tag names the source commit that built the image; it is not a
content digest and the registry may repoint it, which is why the digest is what
resolves. The tag is kept alongside so the reference stays readable: on a
`container:` or Compose `image:` key as a trailing comment, and on a `docker run`
invocation in the comment above the step, because a shell line continuation must
end in `\` and cannot carry one.

Pin whatever `docker buildx imagetools inspect` reports — the index digest for a
multi-architecture image, the manifest digest for a single-platform one. Never a
per-platform digest dug out of `--raw`, which would nail a multi-architecture
image to one architecture.

When updating an image:

1. Merge the bump in the container image repo, which builds and pushes the new image. For an upstream pinned by tag and SHA, Renovate opens it; [`docs/containers.md`](docs/containers.md) links each image repository's README for the detail
2. Resolve the new tag to its digest — `docker buildx imagetools inspect <repo>:<tag> --format '{{.Manifest.Digest}}'`
3. Update the digest and the accompanying tag comment in all files that reference it (see [`docs/containers.md`](docs/containers.md) for the full list)
4. Rebuild the devcontainer and verify the new tooling works locally
5. Then commit — use `chore: bump <image> image to <sha>`

---

## Banned API Policy (Microsoft SDL)

Production code must never use Microsoft SDL banned functions (`strncpy`, `sprintf`, `sscanf`,
`strtok`, etc.). The library uses `SolidSyslogFormatter` for string building and `strtol` for
parsing — this is deliberate and must be maintained.

Test code uses the `SafeString` abstraction (`Tests/Support/SafeString.h`) instead of calling
`strncpy` directly. CMake selects the platform implementation at build time:

- **Windows** (`SafeStringWindows.c`): wraps `strncpy_s` with `_TRUNCATE`
- **Default** (`SafeStringStandard.c`): wraps `strncpy` + null-terminate

SafeString is compiled into test executables only — never linked into the production library.

`_CRT_SECURE_NO_WARNINGS` was removed from CMakeLists.txt and must not be re-added.
`memset`, `memcpy`, and `strcmp` are not SDL-banned and do not trigger MSVC C4996.

---

## Bash execution rules

- The Bash tool runs in a persistent session. The working directory is
  dynamic — it is NOT fixed at the launch directory and persists across calls.
- Prefer absolute paths in all file and shell operations. Do not rely on the
  current working directory being where you expect it.
- Do not use bare `cd` to move between dependent steps. If a sequence needs a
  specific directory, chain it in ONE command with `&&`
  (e.g. `cd /abs/path && cmd`) so the directory and the command succeed or
  fail together.
- Never issue multiple parallel Bash calls that depend on shared session state
  (working directory, environment variables, or each other's output). Run
  interdependent commands sequentially in a single Bash call.
- Only parallelise Bash calls that are genuinely independent and read-only
  (e.g. `git status`, `git diff`, `git log`).
- If a command fails, do not assume the session state (including cwd) is intact;
  re-establish it explicitly before continuing.
