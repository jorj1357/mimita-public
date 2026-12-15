# jorj1357 Hiring Portfolio

Status: TARGET CONTRACT, source implemented; browser review passed locally; production deployment blocked on human decision for the stale website release backlog (migration 009)
Issue: `issue-26f37e25bb69`
Route: `/jorj1357/portfolio`

## Purpose

Help a prospective teammate or employer understand within seconds what the
author can build and how they work. The page shows concrete systems and reasoning
through diagrams, motion, and short explanations. It keeps the existing Mimita
black-background and MingLiU visual identity while giving the portfolio its own
clear navigation and visual rhythm.

## Scope

This contract covers one public, responsive portfolio page. It does not change
the rest of the website, claim that illustrative graphics are captured game
footage, or imply that every in-progress editor or physics target is complete.

## Evidence contract

Good visible outcomes:

- `portfolio.route.ready`: the exact route renders the portfolio title and
  section navigation without a not-found page.
- `portfolio.case.visible`: each featured case shows a title, a visual, the
  author's role, and a grounded explanation.
- `portfolio.status.clear`: completed, in-progress, and illustrative material
  is labeled distinctly.
- `portfolio.navigation.works`: navigation links reach their named sections.
- `portfolio.contact.visible`: a recruiter can reach the GitHub project and
  email contact from the page.
- `portfolio.responsive.usable`: content and navigation remain readable and
  operable at desktop and narrow mobile widths.

Bad outcomes:

- `portfolio.claim.unsupported`: the page describes a target as shipped or
  presents a mock diagram as real gameplay evidence.
- `portfolio.navigation.broken`: a visible section link points nowhere.
- `portfolio.layout.overflow`: essential text or controls are clipped on a
  narrow viewport.

## Content and visual contract

1. The first screen communicates a plain-language value statement, the type of
   work the author can contribute, one visual, and a contact/work link.
2. Sections cover engine/gameplay, authoritative multiplayer, physics and
   iteration, development workflow, AI-assisted problem solving, active
   learning areas, and contact.
3. Show the client-to-server-to-client path as a labeled conceptual diagram.
   Explain that the server runs at 60 Hz, validates actions, simulates state,
   and distributes accepted state. Do not assign fixed network latency to it.
4. Show build iteration as a sequence of approaches and their reasons:
   rebuilding all sources, reusing unchanged outputs, precompiled headers, and
   loading a replaceable game DLL. Identify this as a development progression;
   do not fabricate per-stage timings or generation counts.
5. Visuals use sharp pixel edges, restrained neon accents, dark panels, and
   motion that can be disabled by reduced-motion preferences. Until real clips
   are supplied, diagrams and the hero scene say `illustrative`.
6. State that AI is used as a collaborator: define the goal, break it into
   inspectable work, run experiments, and review behavior. Attribute the
   direction and integration to the author without claiming sole authorship of
   every generated line.
7. Active creator-suite work is labeled in progress. The page says what the
   author is learning honestly, without turning lack of memorized facts into a
   fake weakness or claiming expertise without evidence.

## Ordering and ownership

The page is an independent React route and owns its section navigation and
illustrative portfolio graphics. Existing website-wide layout and account
components do not own portfolio content. Real video can replace an illustrative
panel later without changing the case-study structure.

## Failure modes

- A direct URL load may fail if the route is missing.
- A CSS animation may distract or harm motion-sensitive visitors; reduced-motion
  mode must stop nonessential motion.
- A mock can be mistaken for real footage; persistent labels prevent that.
- Long-form content can bury the answer; headings, section links, and short
  summaries keep scanning fast.

## Performance budget

Use CSS and inline vector diagrams for the first draft. Do not add a large video,
third-party animation runtime, or remote asset dependency. The hero animation
must be decorative and non-blocking.

## Acceptance

- `/jorj1357/portfolio` loads directly in the Vite app.
- Hero, section navigation, networking flow, build progression, work examples,
  AI collaboration, learning/current work, and contact are present.
- Desktop and mobile layouts preserve readable type, visible labels, and working
  links.
- No unsupported numerical claims or unlabeled mock gameplay captures appear.
- Browser review is performed at desktop and mobile widths before calling the
  draft complete.

## History and open items

- 2026-12-15 local review (agent `mobile-controls-toggle`): Vite production build
  passed; `/jorj1357/portfolio` loaded directly in the in-app browser with no
  console errors. Confirmed black body background, MingLiU font, all seven
  sections, working section hash links, working workflow tabs, contact/GitHub
  links, and no horizontal overflow at 1000 px and in a 390 px frame. Removed an
  unverified real-name footer label and used `JORJ1357`. Production
  `mimita.fun` still serves a Sep 7 build without the route; the documented
  website release path `f94b5636..HEAD` includes `009_social_features.sql`,
  which requires separate human approval.
- First draft: visuals are diagrams and a stylized motion scene, not supplied
  gameplay recordings. Replace or supplement them with real footage after the
  user picks which clips to feature.
- No sound autoplays. A music player can be considered later with a user-picked
  track and explicit play control.

## Decision log

### 2026-12-14 — Visual-first single-page portfolio

Decision: Create an independent `/jorj1357/portfolio` route with a black,
pixel-edged visual language, a fast-scanning hero, concrete systems diagrams,
an honest build progression, AI-assisted workflow, current learning areas, and
contact links.

Rationale: The user wants hiring readers to understand the author's strengths
through visuals and concrete examples as quickly as possible, while retaining
the existing black Mimita look. Actual game footage is not yet selected, so the
first review uses clearly labeled illustrations and leaves video/music as a
later content choice.

Evidence/context: `issue-26f37e25bb69`, user context `ctx-df534e089dd9`.

Agreed by: user request and portfolio-draft implementation.
