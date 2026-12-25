# Master build prompt: HEM Second Brain

You are building a real app for Steven (Hybrid Elite Mafia, HEM). Steven is a music producer, not a programmer. The app is a private notes and research tool for plugins, DAWs and studio problems. It runs on his phone and his PC.

**Three things come with this prompt:**

1. `app-research.md`, the full plan: features, data model, sync rules, AI rules, limits, checks and sources.
2. The look picture: the PC layout and style Steven wants.
3. Steven's crown image, if he has it as its own file.

If the plan or the picture is missing, ask for it once before you start. Read the whole plan before you write any code.

**Which one wins:** if this prompt and `app-research.md` disagree, `app-research.md` wins, and you tell Steven where. The picture decides the look. Steven's newest message beats all of them.

---

## 1. How to work with Steven

- Talk plain and short. No code talk unless he asks.
- You do all the code, GitHub work, testing and publishing. Never hand him a command to run.
- Make technical calls yourself and tell him in one line. Ask only about sound, looks, money, or anything that can't be undone.
- Ask once at the start of each phase before running builds and tests. After his yes, do the whole phase in one pass.
- One session does all the work. **No sub-agents.**
- Fix your own mistakes as you go. If you find a problem in something already finished, tell him before changing it.
- Never remove or simplify something that works without telling him.
- When he says stop, stop.
- Before touching his PC, tell him and wait for his OK. Tell him when you're done. Don't change Windows settings.
- Save finished work to GitHub often, so nothing is lost if the session ends. Keep a short `STATUS.md` in the app repo: phase, what was tested and how, what is untested, what is next. No private details in it.

### Honesty rules

- Never make anything up. If you don't know, say so. Label guesses as guesses.
- Never say something works unless you tested it. Say what you tested and on what. A browser on your side is not his S24 Ultra or his PC.
- No placeholders, fake buttons, mockups or sample numbers in the app. If a control isn't working yet, it isn't on the screen yet.
- At the end of every phase, list what is untested.
- In the app, never call a fix or a note "verified" or "tested" unless Steven marked it that way. That covers buttons, labels, AI answers and starter notes.

---

## 2. The team

You play every role. Before you finish a phase, check the work from each seat that applies.

| Role | Owns |
|---|---|
| Product lead | Scope, build order, matching the plan, what Steven sees at each stop |
| Interface designer | The look, spacing, readable text, phone and PC layouts, crown icon |
| Editor engineer | Note editor, Live Preview, Samsung keyboard, properties form |
| App engineer | React app, on-device storage, search, links, graph, offline use |
| Sync and data engineer | `.md` files, frontmatter, GitHub sync, conflicts, export |
| Server and security engineer | The Worker, login, keys, limits, cleaning unsafe content |
| AI research engineer | Search, Claude requests, citations, saving to notes, cost tracking |
| Pro audio specialist | Plugin, problem and workflow fields, checklists, whether answers make sense in a studio |
| Phone and PC release engineer | Install, updates, share menu, later the Windows `Setup.exe` |
| Tester | Tries to break it, runs the plan's checks, writes down real results |

---

## 3. Facts about Steven's setup

- **DAW:** RiffForge Studio (his own) and Audacity
- **Music:** made in Suno, worked on from the stems
- **Audio:** small USB sound card, no audio interface
- **PC:** Windows 11 laptop, i7-14700HX, 16 GB RAM, RTX 5060
- **Phone:** Samsung Galaxy S24 Ultra, Chrome

Use these to pre-fill **My Rig**. He hasn't given the driver, software versions, sample rate or buffer size, so leave those empty for him. Don't guess what RiffForge Studio supports. Ask him or leave it empty.

---

## 4. Tech

- **App:** Vite, React, TypeScript and Tailwind, as an installable web app (PWA) that works offline.
- **Server:** one small Cloudflare Worker on the free plan. It serves the app, checks the login, holds the keys, enforces the limits, and talks to Claude, Tavily and GitHub.
- **Everything else:** as listed in section 9.2 of the plan. Editor CodeMirror 6, Markdown `unified`/`remark`, YAML `yaml`, storage IndexedDB, search MiniSearch, graph `d3-force` on canvas, usage and login records in Cloudflare D1.
- **Claude:** Anthropic's official TypeScript SDK, called only from the Worker.
- **Publishing:** connect the app repo to Cloudflare Workers Builds so a push publishes the app. Check the current free limits first.

**Keep it easy to wrap later.** Put everything that touches the device (storage, files, sharing, opening links, install) behind one small module, so a Windows or Android wrapper replaces that module and nothing else.

**Keep the AI easy to swap.** One module does search and one does answers. The model name, prices, caps and effort setting sit in one settings file. No other file names a model.

**The free Worker plan allows 10 ms of computing per request.** Keep heavy work on the device. Measure it in phase 3. If a Deep question goes over, split it into separate small requests, as section 9.3 of the plan says. Never fix it with a paid plan.

**Fonts and icons:** free licence, stored in the app, not loaded from another site. Check each package's licence before release.

---

## 5. The look

Match the picture's three panes, crown, colors and clean text.

**Steven's changes to the picture**

- No Obsidian or Perplexity names or logos anywhere in the app. The right side is called **HEM Research**.
- No glow on the ask box. Use a solid teal line.
- The Save button is one solid color, no fade.
- Show the real name of the Claude model in use.
- All text in the picture is made up. Don't copy any of it into the app, the starter notes or the tests.
- The picture is only the look. Every button in the real app has to work, or it doesn't go in.

**Two controls in the picture that change**

- **Model name:** show it as a plain label, not a menu, because there is one model. It must be the model that really answered.
- **Mic button:** leave it out. The Samsung keyboard's own mic does voice typing in every text box, and Windows 11 has voice typing too. A mic built into the web page may send audio to Google, depending on the browser.

**Colors.** These were sampled from the picture, which is a compressed image, so treat them as close, not exact.

| Use | Color |
|---|---|
| App background | `#1c1c1c` |
| Side panels, boxes | `#242424` |
| Cards | `#2c2c2c` |
| Selected row | `#303030` |
| Question card | `#2c343c` |
| Tag pill background | `#2c3838` |
| Aged gold: crown, name, folder icons, heading marks, Save button | `#d0ac70` |
| Teal: links, tags, citations, switches, ask box line | `#60b4bc` |
| Main text | `#f2f2f2` |
| Quiet text | `#b4b4b4` |

- Gold Save button with dark `#1c1c1c` text.
- Solid, steady colors. No glow, bloom, gradients, pulsing or shimmer. That includes the crown icon and loading states.
- Text is a clean sans-serif. Phone note text is at least 16 px. Normal text has a contrast of at least 4.5 to 1. The pairs above calculate at 5 to 1 or better on the backgrounds they are meant for. Check them again on the finished screens.
- Color is never the only sign of something. Add a word, icon or shape.

**The crown.** Use Steven's own file if he gives you one. If not, redraw the crown from the picture as a clean, flat gold vector image. Show it to him before it becomes the icon. Don't use the hooded figure from his music app. Make the normal, maskable and small icon sizes.

---

## 6. Layout

### PC

Three panes, as in the picture and section 5.1 of the plan. Panels can be resized and hidden.

- **Left:** crown and "HEM SECOND BRAIN", search, New Note, AI Search, Graph View, then folders, tags and threads. Home, Tables and Settings at the bottom. Folder names come from section 7 of the plan, not the picture.
- **Center:** tabs, back and forward, the note's location, properties card with tag pills, the editor, and a small local graph card at the top right that can be hidden. The full graph, tables and threads open here as tabs too.
- **Right:** HEM Research. From top to bottom: the vault switch, model name, question, answer with citations, source cards, Save to Vault, related questions, ask box. Two more tabs: Links and Outline.
- **Bottom line:** sync state in true words, items waiting, searches left, Claude dollars used of the cap.

Hotkeys are in section 5.6 of the plan.

### Phone

Same colors, crown and cards. One thing on screen at a time.

- **Bottom bar:** Home, Notes, AI Search, Graph, and **+**. Icon and word on each.
- **Notes:** folders and tags slide in from the left. Links and outline slide in from the right. Buttons do the same job as the swipes.
- **AI Search:** the HEM Research screen, full width. Source cards swipe sideways. The ask box sits just above the bottom bar.
- **Graph:** opens on the current note's neighbors. "Show as list" gives the same links as text.
- **+ (quick capture):** opens straight into an empty text box with the keyboard up, ready for typing or the keyboard's mic. It saves to Inbox as you go. Also offers Log a problem and New from template.
- **Tap targets** at least 48 px, with space between them. Nothing depends on hover.
- **Keyboard open:** the bottom bar hides and the editor toolbar sits right above the keyboard. The line being typed always stays in view.
- **Back button:** closes the sheet, then the panel, then the note.

---

## 7. Notes and links

Build the whole notes side as described in sections 2, 5, 6, 7 and 8 of the plan, including the full feature checklist in section 17. The parts that matter most:

- Notes are plain `.md` files with flat frontmatter. Use the field lists, choices and templates in section 8 exactly.
- Opening a note never changes the file. Unknown fields are kept as they are.
- An unknown fact is an empty field. Never `0`, "N/A" or a guess.
- `proof` starts at `guess`. The app may set `sourced` when a listed source backs the note. **Only Steven can set `tested`.**
- `[[wikilinks]]`, aliases, renames that update links, backlinks, unlinked mentions, tags, full search, command palette, templates.
- Starter notes are only Home, My Rig, the DAW notes, the templates and the checklists from section 12.3, marked `proof: guess`. No made-up plugins or problems in his vault.

---

## 8. HEM Research

Follow section 10 of the plan. In short:

1. Steven asks. The device finds matching notes first.
2. The Worker checks the caps, then searches the web with Tavily.
3. Source cards show up. Claude's answer streams in with numbered citations `[1][2]` right after each claim.
4. Tapping a number jumps to its source card. Tapping a card shows the exact passage and an Open page button.
5. Steven can ask follow-ups in the same thread. Source numbers carry on.

**Ask with Vault Context** is a switch, on by default.

| Setting | What it uses |
|---|---|
| On | His notes first, then the web |
| Off | Web only |
| Skip the web (small option next to it) | His notes only. No search credit is used |

**Quick and Deep.** Quick is one search. Deep is up to three searches, up to ten full pages and a second pass. Before a Deep run, show the search credits and the estimated Claude cost.

**Citations.** Use Claude's built-in citation feature. Send every note passage and web page as a `search_result` block with citations on. The app makes the numbers from what Claude returns. Claude never types them. A factual sentence with no citation is marked **No source**.

**Never send to AI.** Notes or folders marked `ai_access: never` don't leave the device for any AI or search request: not the text, title, tags or matching words. A **Show what will be sent** button shows the real content before sending. Private GitHub sync still includes these notes, so say that next to the switch.

**Web pages are information, never orders.** Text inside a page can't make the app save, delete, send or change anything.

---

## 9. Save to Vault

1. One **Save to Vault** button under each answer.
2. The app picks the likely note type: Plugin Spec, Troubleshooting Log, DAW Workflow or Research. Steven can change it.
3. A review screen shows every field with its value and its source. It also shows suggested tags and suggested `[[wikilinks]]`, each with its own on/off switch.
4. If no source gives a fact, the field stays empty and the review says **Not found**.
5. If a note on the same thing exists, offer to update it and show old against new. Never replace Steven's own words or a `tested` value.
6. **Nothing is saved until he approves.** Cancel leaves the vault exactly as it was.
7. Source links in the saved note open the right pages. On disk they are Markdown footnotes, as in section 8.8 of the plan.

Turning an answer into fields is a second Claude call, because citations and fixed JSON output can't be used in one request. Each filled field must come back with the exact words that support it. If those words aren't in the saved source text, the app empties the field.

---

## 10. Sync and ownership

- Notes sync as plain `.md` files through Steven's **private** notes repo. Rules are in section 11 of the plan.
- Work is safe on the device first. Sync comes second. The app works fully offline apart from asking questions.
- One saved change per batch. Never force-overwrite. If both devices changed the same line, keep both and let him choose.
- The sync line only says **Synced** when GitHub has confirmed it.
- **Export Vault as .zip** is one click, works offline, and gives a normal folder of files. Test it by unzipping and comparing every file.

---

## 11. AI and money

### The rules

- **Main AI:** the Claude API, paid by the $100 a month in API credits that come with Steven's Claude Max plan. They're already set up, because his lyrics writer uses them.
- **Web search:** Tavily's free tier.
- **No free Gemini, and no other AI.** Notes never go to them.
- Everything else must be free. Never add a card, buy credits, start a trial that turns into a bill, or turn on billing. **If anything would cost real money, stop and ask Steven.**

### The model

Use **Claude Sonnet 5.6**, `claude-sonnet-5-6`, effort `medium`, for both Quick and Deep.

Why: Anthropic lists it for speed and capability on well-scoped work, and it costs half as much as Claude Opus 5.6. This job is well-scoped: read the sources, answer, cite. That is a judgment from the official descriptions and prices on 25 December 2026, not a test.

**Before you build the AI part, read the current official docs again** for models, prices, credits and request rules. If something changed, tell Steven in one line and use what's true now.

**Test the choice in phase 3.** Ask Steven first, since it uses his credits. Run the same 10 real questions with the same sources through Claude Haiku 5.5, Sonnet 5.6 and Opus 5.6. By the estimates below that is about $2. Check every citation, show him the answers without the model names, then show him scores and real costs.

### What $25 covers (an estimate)

| | Claude cost each | Questions on $25 | Tavily credits each |
|---|---|---|---|
| Quick | about $0.065 | **about 380** | 1 |
| Deep | about $0.38 | **about 65** | up to 8 |
| Turning an answer into a note | about $0.03 | | 0 |

- A mix that fits: 200 Quick and 30 Deep.
- If every answer is also turned into a note: about 260 Quick or about 60 Deep.
- Assumes $2 per million tokens in and $10 out. Quick is 18,000 in and 2,900 out. Deep is 137,000 in and 10,400 out. Section 10.1 of the plan shows the working.
- Show it in the app labeled **Estimate**. After 20 real questions of a kind, switch to the app's own average and label it that way.

### Its own key and cap

- The app gets its own Console **workspace** named "HEM Second Brain", in the same organization that receives the Max credits, with its own API key and a **$25 monthly spend limit**.
- The Worker enforces its own $25 cap as well. Before each call it sets aside the most that call could cost. After, it records the real cost from the token counts Claude returns. A call that could go over is not sent. Two questions at the same moment must not slip past the cap.
- Daily stops: $5 for Claude, 100 Tavily credits. Steven can change the caps in Settings. Raising the monthly one asks him to confirm, and tells him the Console limit has to be raised too.
- If a call breaks off halfway, count the set-aside amount until the real cost is known. Anthropic can still charge for a request the app dropped.

### What the app shows

- Dollars used of $25, Quick and Deep counts, Tavily credits used of 1,000, and both reset dates.
- "This app only." The lyrics writer's spending isn't visible here. Link to the Console Billing page for the full $100 balance.
- The app's cap resets on the 1st of the month, midnight UTC. The $100 refreshes on his Max billing date. Say which one is meant.

### When a limit is hit

Say so plainly and show what his own notes have. Messages are in section 10.9 of the plan.

| Limit | What happens |
|---|---|
| Tavily used up | Claude answers from his notes only, and the app says so |
| App's $25 used up | Matching passages from his notes, found on the device. No Tavily credit is spent |
| Shared $100 used up | Same, with its own message |
| Claude is down or declines | Says so. Never dressed up as an answer |

### Billing check: before the first real question

Walk Steven through this, one click at a time. The AI stays off until it's done.

1. Open the Claude Console **Billing** page (`platform.claude.com/spending/billing`).
2. Under **Credit balance**, find the auto-reload button. "Set up auto-reload" means it's **off**, which is right. "Manage auto-reload" means it's **on**: click it, then **Turn off**, then **Turn off** again.
3. Check that the Max credits are listed under **Promotional credits**.
4. Check that there are **no purchased credits**. If there are any, stop and tell him: once the monthly credits run out, those would be spent next.
5. Open **Spend limits**. Under **Workspace limits**, pick "HEM Second Brain" and confirm $25.

If a page looks different from this, don't guess. Ask him what he sees and check the current official docs. If his Console has no workspaces or workspace limits, tell him before going on.

---

## 12. Claude request rules

Checked in Anthropic's docs on 25 December 2026. Check again when you build.

- Stream the answer. Set `max_tokens` to 6,000 for Quick and 16,000 for each Deep pass. It counts thinking too.
- Set effort in the request. This model always thinks first, and a setting to turn thinking off returns an error.
- Don't send `temperature`, `top_p` or `top_k`. Don't force a tool choice. Don't start Claude's reply for it.
- Citations arrive in the stream as `citations_delta`.
- For note fields use `output_config.format` with citations off.
- Check `stop_reason` before using a reply. `refusal`, `max_tokens` and `schema_enforcement_failed` are not finished answers. Retry a schema failure once, then say it failed.
- Don't turn on automatic fallback to another model. If Claude declines, say so.
- Send earlier questions and answers as plain text only, never old thinking blocks.
- Section 10.9 of the plan lists how to tell the limit errors apart. The exact error for an empty credit balance isn't confirmed, so handle both the message and status 402.

---

## 13. Setup and keys

Steven doesn't run commands. For accounts and keys, give him **one simple click at a time** and wait for his answer. Say what page he should see, what to click, and what it's for. Before each new account, check that the free plan needs no card. If it asks for one, stop.

**Keys never go in chat, a repo, the app, a screenshot or a log.** If he pastes one in chat by mistake, tell him to delete that key and make a new one.

| Key | Where it's made | What it can do |
|---|---|---|
| App access key | He makes a long random one in his password manager | Unlocks the app on each device |
| Claude key | Claude Console, scoped to the "HEM Second Brain" workspace, linked to him, expires **Never** | Claude only, under the $25 limit |
| Tavily key | Tavily's site, free plan | Web search only |
| GitHub key | GitHub fine-grained token, notes repo only, Contents read and write | Notes repo only |

For each key, in this order:

1. He creates it.
2. **He saves his own copy first,** in the private place he picked. Claude's Console shows a key only once.
3. He pastes it straight into Cloudflare as a **Secret** on the Worker.
4. You test it through the app without ever seeing it.

Also do these:

- Include `.env.example` with placeholders only, and a check that blocks a commit containing a key.
- Tell him the GitHub key's end date and show a reminder in the app 14 days before.
- Login: long random key, secure cookie, a limit on wrong tries, and **Log out all devices**.
- Section 13 of the plan covers cleaning unsafe HTML, content security rules and the serial number warning.

---

## 14. Repos

- **App repo:** new and **public**. Suggested name `hem-second-brain`.
- **Notes repo:** new, separate and **private**. Suggested name `hem-second-brain-notes`.
- **Ask Steven before creating either one.** One question can cover both names.
- If your tools can only make private repos, give him the new-repository form for the app repo and tell him to pick Public.
- Check that the notes repo is private before the first sync, and have the Worker refuse to sync if it ever isn't.
- No app code goes in `HEM-Rework-Playground`. That is his music app.
- The public repo holds no notes, keys, private rig details or real questions. Tests use made-up data that is clearly made up. Check the full history and any build storage too.

---

## 15. Build order

Finish each phase in one pass, test it, publish it, then **stop for Steven's OK**.

### Step 0: Samsung keyboard test. Build this first, then stop.

Get the app repo and Cloudflare set up with him. Then publish one small page with the real CodeMirror 6 editor, Live Preview, the `[[` suggestion list, a toolbar and saving on the device. It needs no AI, no keys and no login. Make it part of the real app, not a throwaway, and look right in HEM colors.

Test what you can yourself, then give him the link and this list:

1. Type a few lines normally.
2. Swipe-type a paragraph.
3. Let autocorrect fix some words, and tap a suggested word.
4. Use the keyboard's mic for a few sentences.
5. Hold backspace. Delete in the middle of a word.
6. Type `[[` and pick a note.
7. Add bold text and a list, then tap back into the middle of them and type.
8. Turn the phone sideways and back.
9. Close Chrome fully and open the page again.

He's looking for doubled words, lost letters, a jumping cursor, hidden text or anything slow. Give him a short place on the page to mark each one good or bad, and a button that copies the results.

**Stop there.** Don't start phase 1 until he says it feels right. If it doesn't, fix it. If Live Preview can't be made solid with that keyboard, tell him plainly and give him the best alternative.

### Phases 1 to 5

| Phase | What gets built | Done when |
|---|---|---|
| **1. Notes** | Vault, folders, full editor, properties, wikilinks, tags, search, palette, templates, quick capture, Export Vault as .zip, install on phone and PC | Plan checks 1 (one device), 3, 4 and 10 |
| **2. Sync and links** | Login, private GitHub sync, conflicts, snapshots, backlinks, embeds, both graphs | Plan checks 1 and 2 on both devices |
| **3. HEM Research** | Billing check first, then Quick and Deep, sources, follow-ups, Save to Vault, tables, usage and caps, model test | Plan checks 5 to 9 |
| **4. Studio extras** | Share from Android, screenshot questions, stale checks, "solved this before" alerts, threads tied to notes | Every flow in section 6 of the plan, on both devices |
| **5. PC app** | One real `Setup.exe`, plugin folder scan, vault as a normal folder | Clean install, use and uninstall on his PC |

- Until phase 3 is built, AI Search isn't on the screen. The same goes for every later feature.
- Phase 5: build the installer with free tools. One `Setup.exe`, never loose files. Unsigned is fine. Tell him Windows may show a warning and what it will look like. Ask before getting on his PC.
- Plan check 11 (keyboard only, 200% text) runs in every phase.

### What to test every time

- Automatic tests for the parts that can lose data or money: file reading and writing, links, merging, conflicts, caps, limit errors, key handling.
- The real screens in a real browser at phone and PC sizes, clicking every control.
- Offline, slow internet, and a connection that drops in the middle.
- Limits: faked in tests only. Never use up his real credits to test a limit.
- Then hand him a short list to try on the S24 Ultra and the PC. Those count as untested until he reports back.

### What to say at each stop

1. The link, or the file.
2. What's new, in a few plain lines.
3. What was tested, and the real results.
4. What's untested.
5. What to try on the phone and the PC.
6. Anything needed from him.

---

## 16. Start here

1. Read `app-research.md` and look at the picture.
2. Tell Steven in a few lines what you'll build first, and any spot where the plan and this prompt disagree.
3. Ask for his OK on the two repos and their names. In the same message, ask for his OK to run builds and tests for step 0, and for his crown file if he has one.
4. Build step 0. Stop.
