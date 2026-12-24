# C++ Source Code Similarity Analyzer

This application compares two C++ source files without compiling or executing them. It has a local web interface and a Windows console interface, both backed by the same C++ analyzer. Open the [Visual C++ project](CodeSimilarityWeb/CodeSimilarityWeb.vcxproj) in Visual Studio 2026 with **Desktop development with C++**, or build it from an **x64 Native Tools Command Prompt** in the repository root:

```bat
msbuild CodeSimilarityWeb\CodeSimilarityWeb.vcxproj /p:Configuration=Debug /p:Platform=x64
CodeSimilarityWeb\x64\Debug\CodeSimilarityWeb.exe --demo
CodeSimilarityWeb\x64\Debug\CodeSimilarityWeb.exe file1.cpp file2.cpp
```

Run without arguments for interactive mode. Enter two paths, or use `demo`, `hash`, or `quit`. The build copies the demo sources next to the executable so `--demo` also works from another working directory when launched by its full path.

The native analyzer builds as C++17 and links against the Windows SDK's `ws2_32.lib`. Its tokenizer still recognizes C++20 keywords. HTTP routes are served by Node.js, not by the C++ executable.

## Web interface

The project keeps the native analyzer, samples, and native tests in `CodeSimilarityWeb/`. The `app/` folder contains the website in `public/`, the Node.js server in `server/`, and web integration tests in `tests/`.

After building the analyzer, run the following from the repository root with **Node.js 22.13 or later**. No npm dependencies are required.

```powershell
node .\app\server\server.mjs
```

Open [http://127.0.0.1:3000](http://127.0.0.1:3000) and select **Check Similarity** on Home to enter the workspace. Paste two programs, load local files, or choose **Load Examples**, then select **Check Similarity**. The browser shows the distances, frequency tables, and keyword vectors. Each source is limited to 256 KiB. The server listens only on loopback and removes temporary copies after each comparison. Stop it with `Ctrl+C`.

Select **Features** to learn what the scores measure, **How It Works** for a step-by-step guide, or **About** for the project's purpose, local processing, and limitations.

Use **Enter URLs** for two direct HTTPS source file links on hosts that allow browser requests (CORS). Use **GitHub Repository** for two public GitHub file pages or Raw links, not repository homepages. The browser downloads the files without credentials or redirects, then loads them into **Paste Code** for review before comparison. Private repositories are not supported; use **Upload Files** instead.

Accounts are optional. On **Home**, select **Login → Create an account** and choose a password of at least 7 characters, or sign in with an existing username. Use **Account → Sign out** on Home to end a session. Accounts are stored outside the repository in `%LOCALAPPDATA%\.code-similarity\accounts.sqlite` on Windows, with salted password hashes. Set `CODE_SIMILARITY_DATA_DIR` to use a different local directory. Sessions expire after eight hours or when the server restarts; accounts survive restarts. This sign-in feature is intended for loopback use only.

Home shows a dashboard with a static source preview, analysis signals, and supported input formats. The **Workspace** shows comparison results directly below the form. Use the header **Theme** selector or Home's **Settings** to choose Light (the default), slate-and-teal Dark, or System. System follows the device setting. One saved theme applies to all pages in the browser. Pass the analyzer executable path as an argument to use a different build. Set the `PORT` environment variable if port 3000 is unavailable. To test the web API after building, run `node --test .\app\tests\server.test.mjs`.

To change text size across the site, open **Home → Settings → Font size** and choose Small, Medium (the default), or Large. The browser remembers the choice independently of the theme.

## Reading the report

- **Keyword distance** is the assignment's Euclidean distance: $s = \sqrt{\sum_i (X_{1i} - X_{2i})^2}$. The hash tables count occurrences, and both vectors follow the same C++20 keyword order. For the assignment's example, $s = \sqrt{12} \approx 3.4641$.
- **Identifier distance** compares frequencies over the union of identifier spellings. This is a lexical approximation of user identifiers: it retains names such as `size` and `list` that could be user-defined, but also includes library names written in the program. It does not resolve declarations, expand macros, or evaluate conditional compilation. Comments, literals, and directive lines do not contribute keyword or identifier counts.
- **Combined distance** weights normalized keyword frequency distance at 60%, structural profile distance at 30%, and normalized identifier frequency distance at 10%. Lower is closer. A zero keyword distance only means the counts match; it does not prove the programs are identical or behave the same way.

## Verified examples

| Pair | Keyword distance | Combined distance |
| --- | ---: | ---: |
| Original selection sort vs. renamed selection sort | 0.0000 | 0.1439 |
| Original selection sort vs. matrix multiplication | 4.0000 | 0.2165 |
| Original selection sort vs. linked list | 14.6969 | 0.5984 |

The verification script compiles and runs the four bundled sample programs, checks their comparison results, and exercises tokenization and file errors. Run it from the same developer prompt after building:

```bat
powershell -NoProfile -File CodeSimilarityWeb\tests\Verify.ps1 -Analyzer CodeSimilarityWeb\x64\Debug\CodeSimilarityWeb.exe
```
