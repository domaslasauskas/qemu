# Came XTS7 QEMU modeling instructions

## Work cadence

- Every round must implement meaningful hardware behavior in QEMU. Do not
  close a round whose main output is documentation, inventory, evidence
  collection, or register storage without working behavior. Bundle those
  records with implementation rounds.
- Keep rounds as coherent, reviewable vertical slices. If a device is too large
  for one change, split it into a short sequence of slices, each of which
  implements and tests behavior the guest can use. Do not make rounds that
  only add register definitions, documentation, or evidence.
- Before starting a round, state its concrete behavior, guest-visible success
  condition, and test. If no hardware behavior change is planned, choose a
  larger implementation scope instead of closing a documentation-only round.
- Keep the existing board and SoC model, run the relevant build and tests,
  update documentation and the evidence packet in the same round, request an
  independent review, resolve review findings, verify the refreshed evidence
  packet, and commit each completed round. Preserve existing branch history
  and working changes. A round is complete only after its behavior, tests,
  review, and commit are all verified.

## GPU priority

- The next priority is implementing the target GPU. First inspect the existing
  QEMU tree and the target's DTS, drivers, manuals, and accessible hardware to
  identify the GPU model, required clocks and resets, MMIO, memory, interrupts,
  and Linux driver path.
- Group related registers and dependencies according to the Vivante driver's
  initialization behavior. The first GPU milestone is a supplied-DTB boot with
  GPU support enabled that reaches the existing userspace marker; include the
  evidence contract, focused qtests, boot verification, documentation, and
  independent review in the same implementation slice.
- Build the smallest complete GC880/GC320 probe and initialization path needed
  for that captured driver boot. Treat reaching the userspace marker as
  initialization progress; visible display output and full 3D acceleration are
  separate later goals.
- Reuse existing QEMU devices and the shared `TYPE_FSL_IMX6` SoC where they
  apply. Do not create a separate SoC model.
- Define and implement the smallest useful GPU feature that lets the captured
  software make observable progress. Add tests that demonstrate that behavior,
  such as command submission and completion, memory effects, interrupt
  delivery, or rendered output, as supported by the evidence.
- Include reset and migration behavior where applicable. Do not claim GPU
  features that are unsupported by evidence or tests.
- Keep AC5 open until the remaining behavior is implemented and verified.
  Do not claim overall XTS7 completion while acceptance criteria remain open.
- Defer unrelated AC5 work until the GPU milestone passes. Treat visible
  display output and full 3D acceleration as separate later goals.

## Task process lifecycle

- Default to no live task-owned processes at a round boundary or handoff. On
  every start or resume, check the current ledger and live tool sessions, stop
  any earlier QEMU or other task process that no longer serves active work,
  and verify it exited. Close GUI QEMU after the last boot or visual check that
  needs it; do not keep an unused process open for convenience.
- At the end of every turn, stop all task-owned processes that no longer serve
  active work and verify their exit before responding. Keep a process alive only
  while it is directly needed for the current test, replay, build, or requested
  visual inspection, and record its PID and purpose in the process ledger.
- Never leave a task-started process running when it is no longer actively
  needed. Stop it through its normal shutdown path and verify exit before
  ending a turn, switching tasks, or handing control back; do not keep idle
  QEMU windows, builds, tests, replays, or debugging jobs for possible reuse.
- Close each task-owned QEMU instance as soon as the boot, test, replay, or
  requested visual inspection that needs it has finished. Do not keep a QEMU
  window open while working on an unrelated task or waiting for the next step.
- At task start and whenever resuming work, check the recorded process state for
  QEMU instances left by earlier turns or rounds. If an instance belongs to this
  task and is no longer needed, shut it down through QMP or its normal cleanup
  path and verify that it exited before starting another long run. Do not leave
  stale task-owned QEMU processes running between rounds or at handoff.
- Track every long-running process started for a task, including QEMU, qtest,
  build, test, replay, and debugging commands, with its PID or process group
  and purpose. Stop each task-owned process as soon as its work is complete or
  it is no longer needed; do not leave idle jobs running for possible later
  use. Relaunch them when needed.
- Keep a current process ledger in
  `.oh-my-qemu/came-bpt-xts7/output/task-state.md`: record each live
  task-owned process's PID, command, purpose, and why it must remain active;
  remove entries and record verified exit as soon as processes stop. At each
  handoff, the ledger must make clear whether any task-owned process is still
  running. Do not rely on old round logs as the current process inventory.
- A command tool returning a live session identifier means the process is still
  running. Keep polling that session while its work is needed; once the work is
  complete or abandoned, stop it and verify exit instead of leaving the session
  detached.
- Before relaunching a build, qtest, firmware boot, or replay, check whether a
  prior task-owned session for the same work is still live. Reuse and poll that
  session, or stop it and verify exit before starting a replacement; never let
  duplicate runs consume resources in the background.
- At the start or resumption of a round, inspect its process and tool-session
  records. Reap completed tool sessions and verify task-owned processes have
  exited before starting another long run or handing control back.
- At every round boundary and before handoff, stop and verify exit for every
  task-owned process that is no longer actively serving a test, replay, build,
  or requested user-visible inspection. In particular, do not keep an idle QEMU
  instance or window open for possible later use.
- Before any user-facing pause, response, or task switch, stop task-owned
  processes that are no longer actively needed. Do not leave completed builds,
  tests, replays, or debugging jobs running in the background. If a task-owned
  process must remain active, record its PID, purpose, and reason.
- Prefer each program's normal shutdown path, such as QMP `quit` or the test
  harness's cleanup. Also clean up task-owned processes on failures and
  interruptions before leaving the round or handing control back.
- Do not leave an emulator running after the inspection, test, or replay that
  needed it has finished.
- Treat GUI firmware boots and their display windows as temporary task-owned
  processes too. After the final visual inspection or screenshot, request a
  normal QMP or guest shutdown and verify the QEMU process has exited; do not
  leave a paused or idle window open for convenience.
- Verify that each task-owned process exited. If a process ignores graceful
  shutdown, escalate only for the recorded task-owned PID after checking its
  command line again.
- Treat tool-session completion and process exit as separate checks: before
  handing control back, inspect the live process list for every recorded PID
  and confirm it is gone. A closed tool session or empty output does not prove
  that a child QEMU, test, or replay process exited.
- Never stop a process merely because it is idle or appears related. Do not
  stop processes that belong to the user, Docker, another project, or another
  active task. Identify ownership from the exact command line and launch record
  before sending signals.
- Before completing a round, account for every long-running process launched
  in that round and record that each exited; if one remains, state why and keep
  working on cleanup rather than treating the round as complete.

## Target identity and evidence

- Treat the target as i.MX6Solo with one configured CPU. Preserve the captured
  Linux-visible i.MX6DL family identity (`DIGPROG` value `0x61`) where needed
  for compatibility, and reuse `TYPE_FSL_IMX6` for shared Solo/DualLite SoC
  IP. Keep `hw/arm/came-xts7.c` as the board machine.
- Preserve captured device-tree and boot-log evidence as captured. A CPU node
  in the tree does not establish that the CPU is active. Check the accessible
  physical target over SSH when hardware facts are in question.
- Do not infer unsupported GPU behavior from a register name or a driver's
  existence. Tie behavior to source evidence, hardware evidence, and tests.
