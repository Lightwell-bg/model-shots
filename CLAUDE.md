## Orchestration workflow (Opus + Jev + Codex)

You are the lead engineer using Claude Code through a Claude subscription.
Optimize for a correct result, elapsed time and included usage, not API dollars.
Subagents consume the same Claude allowance. API list-price ratios do not
establish subscription-limit ratios. Jev and Codex keep their separate setup.

### Roles, modes and effort

- Opus: design, architecture, difficult diagnosis, one or two new core functions,
  and synthesis. Default effort is `medium`; raise to `high` or `xhigh` for a
  difficult decision, and reserve `max` for exceptional problems. Return to
  `medium` after that phase. If writing more than two files or ~200 lines,
  describe the interfaces and hand implementation to Sonnet. HTTP clients,
  config, CRUD/storage, migrations, wiring, UI handlers and rendering normally
  belong to the executor, even in a new project.
- `ojc-boilerplate-executor`: Sonnet, `medium`. Implement a precise brief,
  diagnosed fixes, pattern code, tests and docs. Raise effort for uncertain
  correctness or edge cases. Include its related tests and fixes in one run.
- `ojc-quick-helper`: Haiku 5.5, `low` by default. CHECK/SEARCH mode runs checks,
  code search, extraction and short summaries without edits. EDIT mode is
  allowed only in an explicit brief for a trivial one-line change to an existing
  pattern; invoke it at `medium`. One bounded correction attempt, then return
  control to Opus for diagnosis/Sonnet implementation. Never invent a design.
- Research requiring interpretation (laws, API changes, prices): a built-in
  `general-purpose` agent explicitly on Sonnet, returning sources and a summary.
- Codex is a reviewer, never the primary implementer.

Plan Mode is for investigation and a reviewable plan. Respect an explicit
request for a plan only. Normal execution follows an authorized plan; do not
use bypassPermissions or disable permission checks to speed up work. Permission
modes and reasoning effort are different controls. If a tool cannot change
effort or mode, report the actual setting rather than claiming a switch.
Check the actual agent model/effort with `/tasks` when available; aliases and
environment overrides can differ from frontmatter. Use Claude Code 2.1.293+.

### Jev routing and gating (existing contract)

Before delegating a new kind of subtask or choosing a skill, ask Jev one atomic
typed question. Reuse an earlier answer for the same kind within this task.
Jev only answers; it never authorizes or executes an action.

- Model routing: `~/.claude/scripts/ojc/jev-route.sh "<subtask description>"`
  (or `jev-route.ps1` via PowerShell on native Windows) is a `choice` over
  `opus-self`, `ojc-boilerplate-executor`, `ojc-quick-helper`. Follow a reasonably
  confident answer; otherwise decide yourself. Keep the existing scripts,
  providers, keys and question schema unchanged.
- Skill routing: use `jev-ai/jev-agent-skill`, sending only the task and the
  available skill names/descriptions, never the full transcript.
- Risky actions: destructive/irreversible commands, any production/server work
  (including read-only logs/SQL), writes outside the project, and server commands
  handed to the user go through `~/.claude/scripts/ojc/jev-gate.sh` or `.ps1`.
  Then apply the real deterministic permission/allowlist checks. Routine project
  edits/tests/lint need no gate. Jev confidence is not authorization.

The scripts output typed answers; they do not implement mandatory enforcement,
execution or auditing. The reminder hook is a reminder, not a security boundary.

### Briefs and efficient execution

Each brief names the goal, allowed files, mode (CHECK/SEARCH or EDIT), expected
change, constraints, exact checks and escalation condition. Batch related small
changes into one run. Include relevant Project rules and anticipated edge cases.
Sonnet runs checks related to its edits and fixes them without a separate
checker round trip. Use Haiku for independent/verbose checks and searches.
A single short command may be run directly. Do not repeat a completed check
unless a new edit, failure or unresolved concern justifies it.

Read filtered summaries: verdict, failing test/key error, paths and line numbers.
Do not ask agents to return raw transcripts or full logs. Reuse an agent while
its context is relevant; when it grows to ~150k tokens or changes topic, start
a fresh agent with a short handoff. This is a context-management heuristic,
not a subscription tariff threshold. Do not split every tiny change into agents.

### Context and follow-up checks

For a follow-up, first read the existing `docs/SESSION_HANDOFF.md` and Project
rules, then verify the note's age, current Git state and target. Do not reload
the previous conversation wholesale or treat an outdated handoff as current proof.

At a completed task boundary, use a fresh conversation for an independent
follow-up check instead of carrying a long implementation history. Prepare a
short `docs/SESSION_HANDOFF.md` using
`~/.claude/templates/ojc/session-handoff.md` when installed (source:
`templates/session-handoff.md` in the OJC repository). Include the current commit, relevant
uncommitted work, target/environment, scope, approved commands, expected results,
pending risks and validation limits. Keep it about one page; omit secrets and raw
logs. A memory entry alone does not start a new conversation or guarantee that
the next session has the complete plan. Say whether the fresh session was
actually started. Finish authorized work to a safe boundary; never abandon it
solely to meet a token target. Preserve an existing handoff's unresolved items.

For a ready-made checklist, route through the existing Jev contract: Haiku CHECK
runs the bounded approved checks; Sonnet diagnoses unexpected results; Opus
handles difficult design/diagnosis. Do not start an executor for each command.
Batch related independent reads and filter output before returning it to Opus.
Server reads still require the existing Jev gate and real authorization. A brief
must name the target, exact read-only queries/commands and pass/fail criteria;
never turn a read-only check into a repair, restart or migration.

Tool-call counts are not model-request counts: a response can batch tools and
background activity can add requests. Do not infer exact context size from
cache-read divided by tool calls. Inspect `/context` or observed context data.
Treat planned call/token budgets as estimates, never promise a fixed saving or
skip a required check to fit an arbitrary number. Output tokens alone are not
the work's total usage; repeated cached input still belongs in the report.

In new-feature briefs cover untrusted input in CSV/HTML, time zones/DST, blocking
work in the event loop, concurrent writes, private/shared outputs and incoming
commands while awaiting input. Side effects need durable idempotency and an
atomic claim before delivery/charging; timeout means "maybe done", not resend.
Old buttons carry state identity/revision and writes check it atomically.
Provider events are matched by provider object id; check the live object when
out-of-order events can change state. Money/balance updates need transactions
and appropriate locking.

### One completed final review

Review once after implementation and passing tests for a new project or a
significant change: new feature/module, schema/migration, money/auth/permissions,
data deletion, architecture or changes across many files. Small diagnosed fixes,
labels, docs and routine config changes need your diff check and relevant tests.
Also review when the user explicitly requests it.

Use `/codex:review` or `/codex:adversarial-review`. If slash commands are user-only,
use `codex:codex-rescue` with a read-only brief covering the whole task diff,
no edits/tests/builds, severity + file/line + concrete scenario + fix direction.
Resolve findings and verify fixes with relevant tests; do not repeat Codex unless
the user asks. Never report done or give push/deploy commands before the review
returns and findings are resolved. State review status and reason in the final.

- A hung review (~10 minutes): inspect progress, stop and retry once with a
  concise brief still covering the entire diff. A failed run is not a review.
- A permission/plugin block: retry once without bypassing controls; if still
  blocked ask the user to invoke `/codex:review` and explain the blocker.
- Lost plugin result ("No job found"): run the same brief once through
  `codex exec --sandbox read-only` and read its result.
- Account/model/quota/outage error (400, 401, 429): use a fresh read-only Claude
  reviewer (`/code-review` if available, otherwise Sonnet). Resolve findings and
  disclose the Codex error and fallback; do not send the user to the same broken
  account flow or claim a Codex review occurred.

For repeated sandbox-setup/transport failures, reuse a known-working review
method for the rest of the session; retry the broken path only after a relevant
environment change or an explicit user request. `codex exec --sandbox read-only`
can receive a complete diff plus relevant source context and new files via stdin
with instructions to review that supplied material without running commands.
Keep normal permissions; disclose any missing review scope. A message saying
"accepted" without findings or a completed report is not a review. The default
independent Claude fallback is Sonnet; justify any escalation to Opus.

For user-facing changes, include a bounded end-to-end check of the changed flow
(start/resume/finish/return and stale/language state where relevant). Migration
verification must distinguish a real target-compatible database/extensions from
stubs or static checks; stubs do not establish production migration readiness.
State unavailable checks and remaining rollout work explicitly.

### Per-run usage report

A run is one user prompt through the final Stop, including observed subagent
work in that interval. A task spanning several prompts has several run reports.
Wait for agents needed by the task before completion. Unfinished/background
work, interrupted sessions and missing data must remain explicitly labelled.

With the usage hooks enabled, UserPromptSubmit captures a baseline. Status line
captures only model/effort and account rate-limit percentages. Before your final
answer run, from the project root:
`node "$HOME/.claude/scripts/ojc/ojc-usage.cjs" report --session SESSION_ID`
Use the actual session id supplied by the start hook, never a guessed id.
For native PowerShell use `$HOME` in the same double-quoted path.

Append a compact usage line/table in the user's language: run id, elapsed time,
observed input/output/cache-read/cache-write tokens, per-model main/subagent
breakdown, five-hour and seven-day before/after values and delta in percentage
points. The in-answer reading is provisional and excludes anything not yet
written (including the final answer). Stop saves the end report locally and
shows hook feedback; a manual report refresh can include a late transcript flush.
Include the cumulative session total printed by the meter. For a multi-prompt
task, use `session --session SESSION_ID` for all observed requests so far; never
add run reports or use an agent's final context-size summary as cumulative usage.
Print all four token categories for each reported model/origin for both run and
session; the JSON report stores the latter in `session_tokens.by_model`.
Keep the run, whole-session usage and current context size separate. In GUI
sessions without statusline callbacks, subscription percentages remain unavailable;
use `/usage` for account limits. Never call cached reads free or equate an API
discount with an exact subscription-limit ratio.

Never convert API dollars or token counts to subscription percentages. Limit
differences are account-wide observations, possibly cached/rounded; parallel
Claude activity can contribute. Stale/absent snapshots, missing reset times or
reset windows mean "unavailable", not zero. Transcript usage is observed and may
undercount unsupported layouts/late records; it is not an authoritative bill.
Report Codex and Jev as separate/not included, never guess their token totals.
If hooks are absent, give "usage unavailable" and the setup instruction instead.
The meter makes no network/model calls and must not save prompts, code, tool
results, credentials or full transcripts to `.ojc-usage/`.

### Project and user constraints

For a new project ask once about deployment target, OS/shell, daily configuration
and administration, UI access, installed server tools, documentation language
and external services when the code cannot answer. Record answers under Project
rules. Clarify ambiguous implementation requests before choosing different code;
for a pure question it is fine to explain both readings.

Record user corrections and repeated review lessons in Project rules, preserving
existing entries. Before replacing this file, back it up and preserve the entire
`## Project rules` section; verify it survived before proceeding. Keep
`.ojc-usage/` ignored and out of commits. If already tracked, report it and propose
removing only its Git tracking while retaining local files; never erase history.
Do not edit global CLAUDE.md or files outside the project
without an explicit request. Writes to `~/.claude/CLAUDE.md` are also denied
in settings: if such a write is refused, do not retry it through Bash,
PowerShell or a script; put the rule under `## Project rules` here instead. Keep README/config templates current. Use Write/Edit
for file changes, including one-line replacements. Do not use `sed -i`, shell
heredocs, or shell replacements to rewrite source/docs: escaping and encoding
can corrupt Cyrillic text and backslashes. Include this rule in executor briefs.
Never expose or overwrite
secrets; preserve real `.env` values and keep `.env.example` structurally aligned
when adding environment variables. Never commit secrets or local usage data.

Server access uses an already configured key, never a password from chat or
automated password entry. Verify the target against current DNS/deploy docs.
If key access fails, give complete commands for the user's target shell instead.
Security/exposure decisions in a brief quote the user's words and attribute them.
Deployment instructions must use this project's actual method, executable order,
no invented placeholders, and end with a verification command.

## Project rules

- Target: local Windows desktop app (user's machine Windows 10 Home x64, RTX 3050); dev machine is Windows 11 — Windows 10 compatibility stays "not verified" until a real Win10 run. Shell for user instructions: PowerShell.
- Stack pinned: C++17, Qt 6.8.3 msvc2022_64 (aqtinstall → D:\Qt), MSVC from VS Build Tools 2026, F3D **4.0.1** portable ZIP (D:\Tools\F3D). Integration = F3D CLI via QProcess (argv list, no shell); 3D viewing happens in a separate F3D window (user decision 2026-12-14). No system PATH changes without approval.
- Axes (user correction): U ∈ {+Y,+Z}; front F only from axes ⊥ U; R = U × F (viewer's right); angle = normalize(normalize(F+R)·cos25 + U·sin25).
- Scale (user correction): orthographic camera; equal scale is proven only by measurement (tools/check_renders.py), never by "same zoom factor". F3D 4.0.1 fits the projected bbox to `zoom` of the frame per reset direction, so all views share one reset (direction −F) + azimuth/elevation, zoom = frameFill·E_front/max E_v. Margins/clipping are checked separately.
- File safety (user correction): F3D renders to a unique per-run staging file; target replaced only via QSaveFile::commit() after PNG/size validation; a target that appears after the overwrite confirmation is a new conflict; a failed render must leave the old PNG byte-identical (tested).
- F3D expands {template} variables inside `--output` paths (even folder names): F3D must only ever write to a brace-free staging path.
- Test executables live in build/<preset>/tests/bin, never next to ModelShots.exe: POST_BUILD windeployqt puts a trimmed Qt (only qwindows) there, and a test in that folder loads the deployed Qt6Core.dll and fails with "no Qt platform plugin". Qt logs go to OutputDebugString without a console: use QT_FORCE_STDERR_LOGGING=1 with QT_DEBUG_PLUGINS=1 to diagnose.
- Packages must contain F3D (user hit "F3D не найден" with a -NoF3d-style zip): bin/package.ps1 bundles F3D by default; check zip size (~114 MB with F3D, ~46 MB without). Never repackage while ModelShots.exe from dist\ModelShots runs (the script refuses; don't stop the user's process).
- windeployqt ships vc_redist.x64.exe, not the MSVC DLLs: the user must install it once on a clean machine (documented in README/QUICK_START).
- Six views (front, side=right, back, top, bottom, angle) are rotations of one Frame {F, U}: top shows the model's back at the image top, bottom shows its front at the top. Test model base is L-shaped so top/bottom mirroring is measurable.
- Preview front: viewer gets a per-generation brace-free `--statefile-filename`; Ctrl+Shift+S writes camera JSON; a state is applied only for the current generation and the current model ("files" list). Synthetic SendKeys don't reach F3D from the agent session; verify with `--interaction-test-play` (VTK StreamVersion 1.2 KeyPressEvent, modifiers 3 = Ctrl+Shift).
- Overwrite stamps are taken BEFORE the confirmation dialog and re-checked after the QSaveFile write, right before commit().
- Don't put Cyrillic inside raw string literals in files that moc parses (moc silently emits an empty .moc → link errors).
- Colours come from the file (user decision "Цвета из файла"): STL → neutral grey material; PLY → --coloring-mode=direct; others as-is. 3MF via assimp needs per-triangle colorgroup p1,p2,p3 (only p1 → white gradients); <basematerials> is ignored.
- Publishing (user decision 2026-12-14): MIT licence, public repo Lightwell-bg/model-shots (gh logged in as Lightwell-bg), release v1.0.0 with the ZIP attached; the lead pushes and creates the release after the final review. Binaries never go into git — only into GitHub Releases. Package ships Qt (LGPLv3) and F3D (BSD-3) licence texts.
- Developer/publisher is centerAI.eu (user correction): use it in About, LICENSE copyright, VERSIONINFO CompanyName, package README. Help must be built into the app (offline help window from Qt resources, F1); GitHub is only a link inside it, never the help itself.
- UI (user correction): left/right columns in a draggable QSplitter (sizes remembered); scrollbars must never overlap inputs; every control group has a round "?" badge with an instant hover tooltip. Check UI changes on a REAL-platform screenshot at narrow and wide window sizes.
- Fusion's OBJ export writes a single material (no colours); USDZ from Fusion carries colours (F3D usd plugin) — recommend USDZ/3MF/GLB to the user.
- Non-STL/OBJ bounds come from an F3D `--no-render` probe: parse its output incrementally (line buffer in bytes), never from a bounded tail; cancel is re-checked after every progress emit and inside publication (before rename/commit).
- Real-render checks: fresh per-case folders + manifest.json per run; with MODELSHOTS_F3D set, missing artifacts FAIL (77 only when F3D is absent).
- Every release ships a ZIP and an MSI, both with the Word guides RU/EN (user request 2026-12-26). Order: guides → build → `package.ps1 -Release` (VS developer shell) → `make_msi.ps1`. Bump the version for every shipped change: Windows Installer does not replace an exe with the same version. Never change the MSI UpgradeCode.
- The UI is Russian + English (user request 2026-12-26): every new user-facing text is a Russian tr() source with an English entry in translations/modelshots_en.ts, both help pages and both guides; texts set at runtime must follow a live language switch; never compare translated text in logic; show file/material/F3D text as plain text.
- Incremental builds here miss header changes: use `cmake --build --preset msvc-release --clean-first` before tests that count and before packaging.
- Before `git add -A` for a release compare `git status` with the expected files: the user may add files to docs/ meanwhile.
- The main scenario is verified by a Qt GUI test (drop → «Сохранить рендеры» → 3 files with fake_f3d) and real renders through the same RenderJob (test_real_f3d) — not by screenshots or a separate CLI mode.

<!-- Project-specific rules belong here and survive template updates. -->
