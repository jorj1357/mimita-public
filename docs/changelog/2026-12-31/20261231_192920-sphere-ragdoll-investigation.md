# Sphere and ragdoll investigation

- Session sphere-ragdoll-investigation
- Status investigated

## Findings

The live client in run 20261231_191530 recorded ragdoll and collision events.
The reported arm penetration was not reproduced or measured from those events.
The authored sphere builder omits the final latitude band in its triangle loop.
This is a source-level explanation for a possible hole, pending runtime verification.

## Follow-up

Issue 5810e023e925 records the sphere report and source finding.
RAG-011 and RAG-017 require limb contact and extension collision checks.
No source, configuration, or live process was changed.
