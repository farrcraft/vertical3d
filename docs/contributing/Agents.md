# Working With Agents

How several coding agents work on the open plans at once: an orchestrator session hands out plan
steps, an agent does each step, and every decision goes to the owner. This page is for whoever
starts that work or picks it up after a restart. [sdlc.md](../sdlc.md) says how a plan, a decision
and a change move through the repository, and this page adds only what parallel work needs.

## Terms

- **Owner**: the person who owns the repository. The owner chooses every decision and approves
  every push.
- **Orchestrator**: a session that assigns plan steps to agents and changes no code. The
  `orchestrate` skill in `.claude/skills/` holds its procedure.
- **Lane**: a line of work that runs through several plans in order, such as production or
  animation. The open-plans table in [plans/README.md](../plans/README.md) names each plan's lane.
- **Step agent**: an agent the orchestrator starts for one step of a plan. It ends when the step
  ends. `.claude/agents/step-worker.md` holds its standing rules.

## Roles

The orchestrator does these things:

- It picks the next step of each lane from the plan's step table and its "What blocks what".
- It writes the step agent's brief and starts the agent itself, in the background. The owner
  watches one session, not one for each lane.
- It runs one step of each lane at the same time, when the steps change different files.
- It watches each agent, and looks at one that falls silent.
- It takes each decision an agent raises to the owner.
- It commits each finished step.
- It keeps the files every lane edits: the changelog, the indexes and the plan table.

It reads plans and reports, not code or build output. That keeps its context small enough to last
through many steps.

A step agent does one step. It changes the code and the documents, adds the tests, updates the
plan's state notes, and returns a report. It never commits, and it never makes a decision that
belongs to the owner.

## Where the state lives

A session's context is lost when the session ends. Everything an orchestrator needs to resume is
therefore kept in the tree:

- **Which plan each lane is on**: the Lane column of the open-plans table.
- **Where each plan stands**: its step table and its state notes.
- **The ADR numbers each plan holds**: its Decisions table.
- **Questions waiting on the owner**: the plan's "Waiting on the owner" section. A plan has the
  section only while a question is open.
- **Work not yet committed**: `git status`, and the state note of the step that made it.

A step agent writes its state note as it works, not only when it ends. A note that says what the
uncommitted files are for lets another agent finish the step.

## A step

1. The orchestrator picks a step that nothing blocks and that touches none of the files another
   running step touches.
2. It writes a brief and starts a step agent with it.
3. The agent does the step. It stops at any decision that belongs to the owner.
4. The agent returns a report.
5. The orchestrator acts on the report: it commits a finished step, takes a decision to the owner,
   or records why the step is blocked.
6. While a lane waits on the owner, the orchestrator gives it a step that does not depend on the
   answer.

A lane is not left empty for long. When one lane's step ends and the other's still runs, the
finished step waits to be committed. After 30 minutes the orchestrator starts the lane's next step,
if that step changes none of the files the running step changes. Both finished steps are committed
at the next time no step is running. Where the next step edits a file the finished one changed, the
orchestrator [splits the file between the commits](#committing).

### A silent agent

An agent can wait for something that never comes, such as a file another step was going to add. It
then does nothing, and nothing tells the orchestrator.

- **Every agent is watched.** The orchestrator starts this in the background as soon as it has
  started or resumed an agent, and stops it when the agent reports:

  ```
  node scripts/watchagent.ts <agent id>
  ```

  It ends once the agent has done nothing for 15 minutes. The orchestrator then looks at the
  agent's last actions, the build lock and the times of the step's files. It resumes an agent that
  is stuck, with what it needs to go on. It watches again an agent that waits for a long command of
  its own, with `--minutes`.
- **A step is running only if it was looked at.** Before the orchestrator tells the owner that a
  step is running, it checks when the agent last did something.
- **When a step ends, the other agents are told.** The orchestrator sends each running agent what
  the finished step added or left out that bears on its work. A report that names a failure in
  another step's files is sent to that step's agent at once.
- **An agent never waits on another step's files.** It does not wait for a file, a name or a test
  that another step is expected to add. It builds again a few times over 10 minutes. If the other
  step's files still stop it, it finishes what it can without a build and reports that it is
  blocked, naming the file.
- **Every wait ends by itself.** A loop that waits for something has a limit of 10 minutes, and
  fails when it reaches it.

### The brief

A brief is the only account of the task the agent receives. It names:

- the plan and the step, by link;
- the files and libraries the step may change, and those another running step is changing;
- what the orchestrator has already ruled out, and the owner's answers that bear on the step;
- the ADR numbers the step may use;
- the suites and apps the step is tested through.

A brief does not repeat the plan or this page. The agent reads both.

### The report

A report takes one of three forms:

- **Done**: the files changed, the tests added and run with their results, the gates run, and the
  entries the step adds to the changelog and the indexes.
- **Blocked**: what stops the step, and what was tried.
- **Decision needed**: the question, the options, a recommendation, and what the step can still do
  without the answer.

## Decisions

A step agent stops at a choice that meets the ADR test in [sdlc.md](../sdlc.md#2-decide). It also
stops where the plan says the owner chooses. It makes any smaller choice itself and states it in
its report.

Before it reports a decision, the agent researches how established tools make the same choice. It
states the criteria and compares every option against them on design merit. The work an option
takes is not counted against it. Neither is reversing an earlier ADR, when there is evidence for
the reversal. The agent weighs what the code will grow into, not only the step in hand.

The orchestrator writes the question into the plan's "Waiting on the owner" section before it
asks. A question asked and not yet answered is still there after a restart. Once the owner
answers, the orchestrator removes the entry. The ADR is drafted after the owner chooses.

## ADR numbers

A plan reserves a block of ADR numbers when it is drafted, and lists them in its Decisions table.
A step takes numbers only from its own plan's block. The "next record" line of the [ADR
index](../adr/README.md) counts only the records that are written, so a new plan starts its block
after the last number any open plan reserves. A reserved number that a later step shows is not
needed stays in the index as a number with no record.

## The shared tree

Every lane works in one working tree, on the one working branch. A git worktree is used only for
work that builds nothing, such as drafting a plan or an ADR. A worktree that builds needs a build
tree and a vcpkg install of its own.

- **Lanes keep apart.** The orchestrator never runs two steps at once that change the same files.
  A reader that both lanes extend, such as the glTF reader in `api/asset/media`, takes one step at
  a time.
- **Builds take turns.** Every ninja and ctest run goes through `scripts/lock.ts`, which holds
  the lock `out\build\build.lock` while its command runs:

  ```
  node scripts/lock.ts -- scripts\build.cmd v3dtest_image
  node scripts/lock.ts -- scripts\test.cmd -R image
  node scripts/lock.ts --status
  ```

  A run that finds the lock held waits for it. A lock whose process has ended is taken over, and
  so is a lock with no record once it is a minute old and nothing is building. A whole-tree
  build, the analysis trees and `failsfirst.ts` run only when no step is running, and through the
  lock as well.
- **An error in another lane's files is that lane mid-edit.** The agent builds again after a minute,
  for up to [10 minutes](#a-silent-agent).
  It never edits a file outside its brief.
- **No agent changes the index or the checkout.** A step agent runs no `git stash`, `checkout`,
  `reset`, `restore`, `add` or `commit`.

## Committing

The orchestrator commits, one step at a time, while no step is running. The pre-commit hook takes
unstaged edits off the disk while it runs, so an edit made during a commit is lost. The hook's
gates check the whole tree, so another lane's open finding fails the commit.

- The orchestrator commits only the step's files, with `git commit -- <paths>`. Where two steps
  changed one file, it stages only the first step's lines of it, and commits what is staged.
- A step that adds files is committed before one that only edits. The hook leaves untracked files
  on the disk while it stashes edits.
- A step that changes C++ is committed once `scripts\portable.cmd syntax HEAD` passes, which
  [checks its files with GCC and Clang](Build.md#building-off-msvc). It checks every uncommitted
  file, so a failure in another step's file is sent to that step's agent.
- The message follows [sdlc.md](../sdlc.md#3-build), and names the plan's step and the ADRs it
  implements.

Pushing and CI belong to the owner. The orchestrator asks before each push, after
`failsfirst.ts`, the whole analysis tree and `scripts\portable.cmd syntax "@{u}"` pass. It never
starts, reruns or cancels a CI run unasked.

## Context

- **One step for each agent.** A step too large for one agent is split in its plan first.
- **The orchestrator stays lean.** It runs long commands in the background and keeps a report,
  not the files behind it.
- **The orchestrator restarts itself** when its context grows large, after a step is committed.
  A fresh session resumes from the tree.

## Resuming

A new orchestrator session resumes in this order:

1. Read the Lane column of the open-plans table, and each lane's plan.
2. Read `git status`, and match each uncommitted file to the state note of its step.
3. Ask the owner each question in a "Waiting on the owner" section again.
4. Commit a step whose note says it is finished and whose tests pass. Start a step agent to
   finish any other.
5. Continue the loop.
