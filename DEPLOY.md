# Publishing Royale Casino as a website

**Short answer: you do not need a backend.** The game engines are compiled to WebAssembly and run
inside each player's browser, so the site is just static files (about 0.6 MB). That means:

| Need | Required? | Cost |
| --- | --- | --- |
| Web hosting | Yes, a *static* host | Free (GitHub Pages, Cloudflare Pages, Netlify) |
| Backend / server | **No** | none |
| Domain name | Optional, only for a nice address like `royalecasino.com` | about $10-15 per year |
| HTTPS certificate | Yes, but automatic | Free |

Without a domain you still get a free address such as `https://yourname.github.io/royale-casino/`.

---

## 1. Build and preview the website on your PC

One-time setup (already done on this PC): install Python and the Emscripten SDK.

```powershell
winget install Python.Python.3.12
# download https://github.com/emscripten-core/emsdk/archive/refs/heads/main.zip, unzip to C:\Users\<you>\emsdk, then:
cd $HOME\emsdk
.\emsdk.bat install latest
.\emsdk.bat activate latest
```

Then, whenever you change the game:

```powershell
cd C:\Users\craig\Projects\AI\Blackjack
.\scripts\build-web.ps1 -Serve        # builds .\dist and serves it at http://localhost:8200
```

`dist\` is the complete website. Everything below is about getting that folder online.

---

## 2. Fastest way online: drag and drop (5 minutes, free)

Pick one:

- **Cloudflare Pages**: dash.cloudflare.com, then *Workers & Pages*, *Create*, *Pages*, *Upload assets*. Drag the `dist` folder in.
- **Netlify**: app.netlify.com/drop. Drag the `dist` folder onto the page.

You get a live `https://something.pages.dev` or `https://something.netlify.app` link at once.
To update, build again and upload the new `dist` folder.

---

## 3. Recommended: GitHub Pages with automatic updates (free)

Every time you push your code, GitHub rebuilds and republishes the site. The workflow file is already in
`.github/workflows/deploy.yml`.

1. **Install Git:** `winget install Git.Git`, then restart the terminal.
2. **Create a GitHub account** (github.com) and a new empty repository, for example `royale-casino`.
3. **Push your project:**
   ```powershell
   cd C:\Users\craig\Projects\AI\Blackjack
   git init -b main
   git add .
   git commit -m "Royale Casino"
   git remote add origin https://github.com/YOUR-USERNAME/royale-casino.git
   git push -u origin main
   ```
4. In the repository: **Settings, Pages, Build and deployment, Source: GitHub Actions**.
5. Open the **Actions** tab, wait for "Deploy website" to turn green (about 2 minutes).
6. Your site is live at `https://YOUR-USERNAME.github.io/royale-casino/`.

Free GitHub Pages requires a public repository.

---

## 4. Add your own domain (optional)

1. **Buy a domain.** Cheapest sensible choice: **Cloudflare Registrar** (dash.cloudflare.com, then *Domain Registration*, *Register Domains*).
   It sells at cost, so a `.com` is about $11.17 a year, with the same price every year and free privacy protection.
   (Some registrars advertise `.xyz` for $1-2, but those renew at $13-20 a year, so Cloudflare ends up cheaper.)
   Pick a name such as `royalecasino.com`, or something shorter and less likely to be taken. Prices change, so check at checkout.
2. **Point it at your host.**

   *GitHub Pages (user R4pidAce):* in Cloudflare open the domain, then *DNS*, then *Records*, and add these. Set every record to **DNS only** (grey cloud), not proxied:
   - four `A` records, name `@`: `185.199.108.153`, `185.199.109.153`, `185.199.110.153`, `185.199.111.153`
   - one `CNAME` record, name `www`, target `r4pidace.github.io`

   Then in the repository go to **Settings, Pages, Custom domain**, enter `yourdomain.com` and save.

   *Cloudflare Pages / Netlify:* open your project, choose **Custom domains**, add the domain and follow the prompts.
   If the domain is bought through Cloudflare, it configures the DNS for you.
3. **Wait** for DNS to update (usually minutes, up to a few hours).
4. Tick **Enforce HTTPS** (GitHub) or leave the default (Cloudflare and Netlify). The certificate is free and automatic.

---

## 5. When would you need a backend?

Not for the game as it is. You would only add a server if you want:

- **Saved progress across devices or after clearing the browser**, which needs accounts and a database (Supabase and Firebase have free tiers).
- **Leaderboards**, which need a database. Take care, because scores sent from the browser can be faked.
- **Multiplayer poker** with real people, which needs a game server with WebSockets.

The hard part, the game engines, already exists, so adding any of these later is manageable. Tell me if you want one.

Note: today the game state lives in the player's browser tab, so refreshing the page starts a new game with a fresh balance.
Saving the balance in the browser (`localStorage`) is a small change if you want it.

---

## 6. Before you launch

- **Keep it play-money only.** Taking deposits or paying out real money would make this regulated gambling that needs a licence, and the rules differ by country.
- **Say so on the site.** The footer already says "no real money is used". A short 18+ note is a good idea.
- **Privacy:** the game collects no data, stores nothing on a server and sets no cookies. If you later add analytics or ads, add a privacy policy.
- **Copyright:** your notice, "© 2026 Craig Dun", is in the page footer. Add a `LICENSE` file if you want to state the terms of use explicitly.

---

## Reference

| File | Purpose |
| --- | --- |
| `src/wasm_main.cpp` | Entry point that lets the browser call the C++ engines |
| `scripts/build-web.ps1` | Windows build: compiles to WebAssembly and assembles `dist\` |
| `scripts/build-web.sh` | Same build for Linux and macOS (used by GitHub Actions) |
| `scripts/serve-web.js` | Local preview server |
| `deploy/_headers` | Cache and safety headers for Cloudflare and Netlify |
| `.github/workflows/deploy.yml` | Automatic GitHub Pages deployment |

The same code also builds the Windows app (`scripts\build.ps1`). In the browser the page uses WebAssembly, and in the exe it
uses the native server, which it detects on its own.
