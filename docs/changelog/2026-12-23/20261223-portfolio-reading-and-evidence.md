# Portfolio reading and evidence

- Task ID: portfolio-visual-update
- Owner: portfolio-visual-update
- Status: implemented, production build and focused checks passed

## Changes

- Left-align the portfolio with headings, dividers, native disclosures and editable CSS values.
- Add personal email copying, a separate About page and project links.
- Replace the foot solver example with recorded C++ build timings and RocketGPU verification scope.
- Describe the AI workflow and add collision illustrations and a Luau example.

## Verification

- Vite production build and focused ESLint checks passed.
- Server-rendered portfolio and About content checks passed.
- The full website test suite reported failures in unrelated database and payment tests.
- Browser clipboard behavior and final visual appearance still need interactive review.

## Decision record

Problem: The centered page lacked clear section boundaries and hid the technical evidence behind a skill selector.

Options: A custom panel system was rejected because it adds interaction code and visual complexity. Plain headings and native disclosures were chosen.

Why this option: The page remains readable and keyboard accessible with simple editable styles.

Falsifiable check: The production page renders the headings, contact disclosure, project details and About route, and focused lint passes.

Design decision: docs/specs/website/portfolio-and-local-development.md
