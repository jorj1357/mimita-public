# issue-f8fdbb3f148f: Concurrent packet edits make the packet codegen gate fail every build attempt

## Human report (verbatim, immutable)

> Build failed twice in a row with codegen check failed: packet_registry_codegen.py while another agent was editing packet sources; a manual --check passed seconds later, then reported stale again.

