# Bron

## Comments

Code should explain itself through clear names. Write a comment only for something important that the code doesn't show,
such as an ordering constraint, a unit or coordinate origin, a GL state quirk, or why a special value is special.

- No doc comments that describe what a class, function, parameter or field is. If it needs that, rename it.
- Keep a comment to one line where possible.
- Before finishing a change, reread the comments you added and delete the ones the code already makes clear.

## Naming

Function names say what sets them apart from their neighbours: `LayoutScreenSpaceCanvases` and `LayoutSingleCanvas`, not
`Build` and `BuildCanvas`.
