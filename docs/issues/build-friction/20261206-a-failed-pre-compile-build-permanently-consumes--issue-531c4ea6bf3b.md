# issue-531c4ea6bf3b: A failed pre-compile build permanently consumes build notes, so a later generation carries the code without its note

## Human report (verbatim, immutable)

> build_notes of generation 1071 do not include payload-pose-fix notes 335087d9b9c7/862a33cb206e even though its snapshot compiled those changed files; both notes were consumed by the failed pre-compile attempt game-dll-20261206T183306068689Z-644550

