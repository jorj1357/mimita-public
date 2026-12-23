# Interactive engineering portfolio

# Decision record

- Problem and evidence. The user wants a quick, visual C++ game engineer portfolio and will provide video footage.
- Options considered
  1. Ship a cropped gameplay GIF, rejected because the user prefers a replaceable video and the source includes debug overlays.
  2. Use an editable video slot with an animated placeholder, chosen.
- Why this option: It lets the creator supply a clear capture and keeps the page useful today.
- Falsifiable check: The build succeeds, and setting the video URL renders a controlled video element.
- Rollback: Restore the prior portfolio page and stylesheet.

# Changes

| File | Change |
|---|---|
| `website/src/pages/Portfolio.jsx` | Role headline, video slot, interactive skills, proof details and cookie joke |
| `website/src/styles/portfolio.css` | Centered responsive layout and stepped placeholder |
| `docs/specs/website/portfolio-and-local-development.md` | Record design decisions |

# Evidence

- Production build, portfolio ESLint and diff check passed.
- Proof data comes from the documented generation 1486 run. The earliest proof time was not independently established.
- Video footage has not been supplied or tested.
- The 15-second reading target has not been measured.
