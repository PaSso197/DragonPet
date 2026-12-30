# DragonPet 1.0.0

A native Windows 11 x64 desktop companion that visualizes ChatGPT and Codex desktop activity. Independent project, unaffiliated with OpenAI. The settings panel is in Chinese.

**Only the ChatGPT and Codex desktop apps on Windows 11 x64 are supported. Web clients and macOS are currently unsupported.**

[Report a device issue or suggest a feature](https://github.com/PaSso197/DragonPet-Feedback/issues/new/choose) · [Browse reports](https://github.com/PaSso197/DragonPet-Feedback/issues)

Press Ctrl+Shift+F6 and choose 关于 (About). Confirm to open GitHub in your browser. Reports are public. Remove chats, accounts and local paths before posting.

[Download v1.0.0](https://github.com/PaSso197/DragonPet/releases/tag/v1.0.0) · Choose DragonPet-1.0.0-Win64.zip for the application. Source archives do not include the executable.

## Try it

Disable client linking in the old version and quit it first. Extract the portable package to a stable short path, verify the checksum and launch DragonPet.exe as a normal user. This build is unsigned. No API key, separate textures or development tools are required.

Use Ctrl+Shift+F3 to toggle the demo. Watch the spinner for ChatGPT, the keyboard for Codex and sleep after two idle minutes. Press Ctrl+Shift+F6 to drag or resize with the wheel. Click 完成 to restore click-through. Double-click the tray icon to edit, or right-click it for commands. Launching a second copy opens settings.

Ctrl+Shift with F2 tests blinking, F4 pauses motion, F5 resets size and position, F8 pins the active supported client until restart and F9 quits. Zoom, frame rate and inertia persist. 恢复默认 resets preferences and disables linking after confirmation.

UI Automation checks local Chinese and English button labels. Browser tabs are unsupported. Client updates or background windows can delay or prevent detection. Return to the client to refresh. No account sign-in is required by DragonPet itself.

Optional linking installs a per-user login entry. A watcher waits for client processes and exits after linking is disabled. Disable linking before moving, upgrading or deleting the app. Check PRIVACY.md for local settings. For a source build use Visual Studio 2022, Desktop development with C++, v143 and the Windows SDK, Release x64. See TESTING.md for checks.

Original code is GPL-3.0-only, without warranty. The project makes no exclusive claim to the fan character design. See LICENSE, ARTWORK.md and Notices.txt.
