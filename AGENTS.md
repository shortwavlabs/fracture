# FRACTURE agent entry point

Read README.md and docs/PRD.md, RFC-0001-DSP-INTEGRATION.md, ROADMAP.md and LICENSING.md before coding. Today's only priority is playable native-JUCE P0; don't start Blender. The public repo must contain evidence and reusable implementation practices, not unrelated private projects or unpublished plans.

Use [Shortwav Labs agent-skills](https://github.com/shortwavlabs/agent-skills). Load current installed SKILL.md and relevant referenced guidance for juce-plugin, guitar-dsp, dsp/dsp-engineer. Use applicable development-coordination, agent-handoff, instruction-governance, research-provenance, resource-budgeting, workspace-housekeeping and release-governance skills. Record installed revision; don't claim tools/gates are active unless verified. Install/update only under the local project's authorization. If a skill is missing or unavailable, record that and proceed safely or block as required; don't imitate a check or invent tool commands. Later UI tasks load guitar-gear-modeling, guitar-gear-materials, guitar-gear-qa and guitar-product-render and JUCE WebView reference as appropriate.

Keep upstream code unchanged unless there is an identified portability/instance-safety need; document narrowly scoped patches with evidence. Prefer an independent audio engine and one canonical parameter map. No DSP changes merely for speed or preference. Never allocate, lock or do I/O in an audio callback. No unbounded queues or large retained test artifacts.

Start by checking git status, repo instructions, claims and current work; follow coordination and handoff requirements before edits. Work in a small reviewable branch/PR; keep baseline untouched. Pin dependencies and source provenance. Propose outbound AGPLv3 license and obtain owner confirmation before licensing original code or distributing binaries. No publication until the release-governance gate and explicit owner approval.

Use concise logs. Keep only reproducible scripts, small golden fixtures where licensed, measurements and summaries versioned. Establish storage budget before builds; no destructive cleanup without the applicable safeguards/authorization. Do not copy private artifacts from other projects. No changes to other repositories or global agent skills as part of this sprint.

At handoff: exact commit, build paths/commands, test evidence, pass/fail/untested state, outstanding risks and next task. A passing build is not a passing audio audition.
