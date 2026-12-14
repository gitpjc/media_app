# Project instructions

- Only capture screenshots of Codex or the application being developed.
  Obtain the user's explicit permission before taking screenshots of any other
  application, window or desktop surface. Scope captures to the selected window.

  - Do not access other files and of directories outside of this project without my explicit permission.    

- Prioritise low memory use and efficient real-time processing.

- Keep the code as simple and easy to understand as possible. Use known and appropriate coding standards for the language you are developing the app in.

- The current implementation scope is the Windows 11 desktop app only.

# Reference Apps

Audio apps:  
https://www.audacityteam.org/  
https://github.com/audacity/audacity  

https://www.ocenaudio.com/

Video apps:
https://www.shotcut.org/
https://github.com/mltframework/shotcut

 YouTube

### Version Numbering

Use the Semantic Versioning numbering standard for all version numbering  

[Semantic Versioning](https://semver.org/)    

### Version History file

Every time you make any change write the relevant details to the ./assets/version_history.json file.    

Refer to ./assets/version_history_example.json file for the format required.   


## Codex Desktop App In-App Browser Usage

For Flutter web previews in this workspace, serve the existing `build/web` output through a live static server at:

```text
http://127.0.0.1:8000/
```

Use Codex’s bundled Node runtime / persistent Node REPL runtime for the preview server. Do not rely on opening `index.html` directly, and do not rely on system Python or system Node being installed.

Before saying the preview is ready:

- Verify `http://127.0.0.1:8000/` returns HTTP `200`.
- Confirm port `8000` is still actively listening after the HTTP check.
- If port `8000` is already serving unrelated or stale content, stop that listener and restart the preview server for the current `build/web`.

If the in-app browser shows `ERR_CONNECTION_REFUSED` or `127.0.0.1 refused to connect`, first check whether anything is listening on port `8000`:

```powershell
Get-NetTCPConnection -LocalAddress 127.0.0.1 -LocalPort 8000 -State Listen
```

If there is no listener, the preview server has stopped or was never started. Restart the static server for `build/web`, then verify HTTP `200` again before asking the user to reload the browser.

