# Radio4G Agent Instructions

## Project scope

Radio4G is an existing embedded radio designed by Paolo Novelli. The hardware is to remain unchanged. The long-term goal is to replace the obsolete Android stack with Linux and a new Radio4G application that preserves the original product capabilities.

The current phase is discovery. Study the hardware, firmware, boot process, peripherals, and documented behavior before proposing Linux bring-up or application implementation. Do not select a distribution, kernel, driver strategy, UI stack, or application architecture until the evidence supports that decision.

## Where to research

Read `README.md` first. Before making a hardware or compatibility claim, consult the relevant evidence:

- `hardware/`: BOMs, board revisions, OrCAD designs, schematics, Gerbers, drill and assembly files, and mechanical drawings.
- `docs/technical/`: architecture, technical descriptions, historical research, and the user manual.
- `docs/algorithms/`: Crossmedialita Seamless and Live Market Button behavior.
- `docs/presentations/`: historical features, mock-ups, interaction concepts, and demonstrations.
- `docs/original-dvd-checksum.pdf`: original file catalogue and checksums.
- `firmware/`: local-only U-Boot, production images, kernels, and device trees. Treat these as evidence; they are intentionally excluded from Git.

Search and compare revisions when evidence is unclear. Cite the file and page, schematic, BOM entry, or firmware artifact behind a conclusion. If the repository does not answer a question, mark it unknown and ask the user. Never invent a hardware fact or silently assume compatibility.

## Working rules

- Investigation is the default. Implementation requires an explicit request.
- Separate confirmed facts, inferences, assumptions, contradictions, and unknowns.
- Challenge initial conclusions and look for conflicting evidence.
- Prefer the simplest adequate approach unless the user asks otherwise. Avoid speculative abstractions, dependencies, tooling, and future-proofing.
- Keep changes small, focused, reversible, and within the requested scope.
- Do not rename or modify original hardware, documentation, or firmware evidence.
- Put concise findings and plans under `docs/research/`.
- Do not flash hardware, alter firmware, choose the final Linux stack, or start product code without explicit approval.
- Historical Android behavior is product evidence, not the architecture for the replacement.
- Keep firmware, credentials, and confidential engineering material out of Git.

Before finishing, review the full diff, remove accidental complexity, re-check conclusions against the evidence, and run verification proportional to the risk. State what was and was not verified. Report confidence, contradictions, open questions, and the simplest useful next investigation.

