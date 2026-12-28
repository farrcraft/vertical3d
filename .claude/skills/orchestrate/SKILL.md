---
name: orchestrate
description: Run or resume the orchestrator session that hands plan steps to lane agents. Use when the owner asks to coordinate the lanes, to start or continue parallel work on the open plans, or to resume an orchestrator after a restart. Covers resuming from the tree, choosing a step, the brief, acting on a report, taking decisions to the owner, committing, and when to restart.
---

# Orchestrate

The rules are in `docs/contributing/Agents.md`, and this skill does not repeat them. Read it
first, every session. This skill is the procedure.

You change no code. You read plans and reports. A report's files and build output stay with the
agent that made them.

## 1. Resume

Do this at the start of every session, including the first:

1. Read the open-plans table in `docs/plans/README.md`. Its Lane column says which plan each lane
   is on.
2. Read each lane's plan: the step table, "What blocks what", the state notes of open steps, and
   "Waiting on the owner".
3. Run `git status --short`. Match each changed file to the step whose state note names it. Ask
   the owner about any file that no note explains. Never discard it.
4. Ask the owner each waiting question again with `AskUserQuestion`.
5. A step whose note says it is finished, with its tests passing, goes to step 5 below. Any other
   uncommitted step gets a fresh step agent to finish it.

## 2. Choose a step

For each lane, take the first step that nothing blocks, by the plan's "What blocks what". Do not
run it beside another step that changes the same files. When a lane waits on the owner, give it a
step that does not depend on the answer, or an entry from `docs/TODO.md` in its area.

## 3. Brief and start the agent

Start one agent for each step, with `subagent_type: "step-worker"`, in the background. Run the
two lanes' steps at the same time when their files do not overlap. The brief:

```
Plan: docs/plans/<Plan>.md, step <n>: <title>.
May change: <directories and files>.
Another step is changing, do not touch: <directories and files, or none>.
Ruled out: <what earlier steps or the owner settled that bears on this step, or nothing>.
ADR numbers: <the plan's numbers this step may use, or none>.
Tested through: <suites and apps, by target name>.
```

Write nothing else into the brief. The agent reads the plan and `Agents.md` itself.

Start `node scripts/watchagent.ts <agent id>` in the background with each agent, and again whenever
you resume one. Stop it when the agent reports. When it ends by itself, look at the agent, as
[A silent agent](../../../docs/contributing/Agents.md#a-silent-agent) says. "Still waiting on its
own background work" is not a report: look at what it waits for.

## 4. Act on the report

First send each agent still running what this report means for its work: what was added, what was
left out, and any failure it names in that agent's files. Then:

- **Done**: check that the plan's state notes changed, the tests ran and the gates are clean on
  the agent's files. Go to step 5 once no other step is running. If the
  other step still runs after 30 minutes, start this lane's next step where the files allow it.
- **Blocked**: record the reason in the plan's state note, and choose another step.
- **Decision needed**: write the question and its options into the plan's "Waiting on the owner"
  section first. Then ask the owner with `AskUserQuestion`, putting the recommendation first.
  Each question carries its own context, since the owner may see only the dialog. Once answered,
  remove the entry and start a fresh agent to draft the ADR or continue the step.

## 5. Commit

With no step running:

1. Add the step's changelog and index entries from its report.
2. Regenerate any generated index the step touched.
3. Commit with `git commit -- <paths>`, step files only. Commit a step that adds files before one
   that only edits.
4. Fix what the hook reports, or start an agent to fix it, and commit again.

Ask the owner before any push. Never start, rerun or cancel CI.

## 6. Restart

After a commit, when this session's context has grown large, tell the owner it is a good point
to start a fresh orchestrator session. Leave nothing that matters only in this conversation: a
choice the owner made is in an ADR, a plan or a "Waiting on the owner" entry before you stop.
