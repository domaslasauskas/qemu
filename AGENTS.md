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

## QEMU process lifecycle

- At the start or resumption of a round, inspect its process and tool-session
  records. Stop any task-owned QEMU or qtest process whose test, replay, or
  debugging session has finished before starting another long run. Do not keep
  idle emulators running for possible later use; relaunch them when needed.
- Track every QEMU and qtest process started during a round, including its PID
  or process group and purpose. Prefer QMP `quit` or the test harness's normal
  shutdown path when work completes.
- Do not leave an emulator running after the inspection, test, or replay that
  needed it has finished. Reap completed tool sessions and verify the
  corresponding task-owned process is gone before starting another long run or
  handing control back.
- Stop task-owned QEMU processes as soon as their test, replay, or debugging
  session is no longer needed. Also clean them up on failures and interruptions
  before leaving the round or handing control back.
- Treat GUI firmware boots and their display windows as temporary task-owned
  processes too. After the final visual inspection or screenshot, request a
  normal QMP or guest shutdown and verify the QEMU process has exited; do not
  leave a paused or idle window open for convenience.
- Verify that each task-owned process exited. If a process ignores graceful
  shutdown, escalate only for the recorded task-owned PID after checking its
  command line again.
- Do not stop QEMU processes that belong to the user, Docker, another project,
  or another active task. Identify ownership from the exact command line and
  launch record before sending signals.
- Before completing a round, account for every QEMU and qtest process launched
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
