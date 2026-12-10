import { spawn } from "node:child_process"
import { createHash } from "node:crypto"

const DEFAULT_AGENT = "opencode"

function textFromParts(parts) {
  return (parts || [])
    .filter((part) => part?.type === "text" && typeof part.text === "string")
    .map((part) => part.text)
    .join("\n")
    .trim()
}

function matchedIssueID(text, eventIssueID) {
  const candidate = String(
    eventIssueID || "",
  ).trim()
  if (/^issue-[a-zA-Z0-9-]+$/.test(candidate)) return candidate

  // Only treat a literal issue ID in the prompt as a match. Topic matching
  // belongs to the post-intake router, which can leave uncertain messages
  // unlinked instead of guessing here.
  const match = String(text || "").match(/\b(issue-[a-zA-Z0-9-]+)\b/i)
  return match ? match[1] : ""
}

function relay(directory, sessionID, messageID, text, eventIssueID) {
  const value = String(text || "").trim()
  if (!value) return Promise.resolve()
  const root = String(directory || process.cwd())
  const script = `${root}/devscripts/agent-coord.py`
  const agent = process.env.MIMITA_AGENT_ID || DEFAULT_AGENT
  const priority = process.env.MIMITA_USER_CONTEXT_PRIORITY || "normal"
  const session = String(sessionID || "")
  const digest = createHash("sha256").update(value).digest("hex")
  const sourceRef = messageID
    ? `${session}:${messageID}`
    : `${session}:${digest}`
  const issueID = matchedIssueID(value, eventIssueID)
  const args = [
    script,
    "--agent",
    agent,
    "context",
    "add",
    value,
    "--source",
    "user",
    "--session",
    session,
    "--source-ref",
    sourceRef,
    "--priority",
    priority,
  ]
  if (issueID) args.push("--issue", issueID)
  const child = spawn(
    process.env.MIMITA_PYTHON || "python",
    args,
    {
      cwd: root,
      stdio: "ignore",
      windowsHide: true,
    },
  )
  return new Promise((resolve) => {
    child.on("error", (error) => {
      console.error("[mimita-user-context] relay failed:", error.message)
      resolve()
    })
    child.on("exit", (code) => {
      if (code !== 0) {
        console.error(`[mimita-user-context] relay exited with code ${code}`)
      }
      resolve()
    })
  })
}

const plugin = {
  id: "mimita.user-context",
  async setup(ctx) {
    await ctx.session.hook("prompt", async (event) => {
      await relay(
        ctx.location.directory,
        event.sessionID,
        event.messageID,
        event.prompt?.text,
        event.issueID || event.issueId,
      )
    })
  },
  async server(input) {
    return {
      "chat.message": async (event, output) => {
        await relay(
          input.directory,
          event.sessionID,
          event.messageID,
          textFromParts(output.parts),
          event.issueID || event.issueId,
        )
      },
    }
  },
}

export default plugin
