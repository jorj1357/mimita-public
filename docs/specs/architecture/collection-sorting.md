# Collection sorting and texture previews

## Behavior

R-COLLECTION-SORT-01: A caller sorts a collection by a projected key in
ascending or descending order. Sorting moves whole records, preserving their
identity. Equal keys retain their input order. Callers define the ordering of
optional values through their projection or comparator. The helper operates
on random-access ranges and does not own UI state.

R-MAP-EDITOR-TEXTURE-01: The map material picker displays each texture as a
square image with its name. Clicking the tile applies that texture to the
current compatible selection through the existing material setter. A missing
image is visibly marked. The picker provides name ascending and descending
ordering using R-COLLECTION-SORT-01. Paging preserves the association between
the displayed image, label and selected material.

## Existing owners / reuse map

The standard library stable sort owns ordering. A small projection wrapper in
src/utils/sort-by.h exposes it to callers. The map editor owns the picker and
selection application. The GUI image renderer owns texture loading. The server
browser in src/gui/menus/online-menu.cpp is the existing reference for sort
modes and has special reachability rules that must remain intact.

## Evidence and failure modes

Good evidence includes picker open with matching thumbnail paths, changing
sort direction with matching labels and paths, and applying the displayed
texture. Reject stale or mismatched identities. A live visual check is required
for appearance. Keep image loading limited to the displayed page.

## Decision log

2026-12-23, issue-0b71e1797c64: Use a projection-based stable sort over whole
records. The user requested a reusable sort and a texture picker proof.
Retain server browser behavior until its special ordering is verified.
Falsifier: reversing order changes which material a tile applies, or equal
keys change relative order.

## Open gaps

Live runtime and visual acceptance remain pending. Server browser migration
requires checking its existing modes and unreachable ping behavior.
