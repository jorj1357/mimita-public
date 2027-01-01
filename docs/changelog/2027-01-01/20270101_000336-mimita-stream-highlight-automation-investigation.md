# MiMITA stream highlight automation investigation

- Session ID: work-8d15a3241d41
- Owner: mimita-stream-clips
- Status: investigated
- Issue: issue-7806d96938fd
- User context: ctx-19e727a0bdbd

## Findings

ClipForge heartbeat asks for a source and waits for manual browser publication.
The existing render plan and FFmpeg pipeline can be reused.
Metricool brand discovery returned UNAUTHORIZED with oauth_client_changed.
No posts were created. Source and review policy remain to be confirmed.

## Decision record

The requested workflow needs automatic highlight selection and a scheduling handoff.
A separate editor was rejected because it would duplicate the existing renderer.
The chosen proposal reuses ClipForge and Metricool after source and policy selection.
A falsifiable check is one authorized source producing a reviewed export and a
single verified planner entry without a duplicate.

## Files

The issue record was added under docs/issues/capability and contains the
verbatim request and the proposed workflow. This changelog records the investigation.
No source or configuration files were changed.
