# Add issue research packets

Add a local helper to preserve a supplied report and collect repository matches for an agent to review. Document the workflow in the issue contract.

## Decision record

The existing issue command accepts required fields but provides little help collecting code evidence. A separate helper keeps research collection independent of the shared issue database. Extending the database to store unreviewed search results was rejected because those matches are not confirmed findings. The specification is in `docs/specs/dev-loop/issue-research-packets.md`.

The helper can be checked by generating a packet with a known source term and a missing term, checking the report and confirming that an existing output cannot be overwritten. These checks passed. The helper does not perform agent reasoning or automatically publish issues.
