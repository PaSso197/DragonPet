# 本地数据说明 / Privacy

- 主程序识别同名桌面客户端窗口，通过 Windows UI Automation 在目标窗口中枚举按钮名称和可用状态。按钮名称可能含用户自定义文本。程序不主动抓取屏幕、不读取输入框正文，不要求 API 密钥。RC1 发布构建不注册开发用 F7 控件名调试快捷键。
- 主程序会在内存中处理进程名、窗口句柄、可执行路径和识别结果。调试输出可能包含进程号、状态与耗时。客户端联动会检查进程及其可执行文件类型。没有内置联网遥测、聊天上传或自动更新。
- hooks.example.json 是未自动安装的可选示例。若自行配置，短时进程将接收客户端发来的完整事件 JSON，可能包含敏感内容。只把事件类型和会话、轮次标识的非加密摘要发给本机桌宠，用于去重。请勿将原始事件附在反馈中。
- 本机当前用户的 HKCU\Software\DragonPet 保存 Zoom、FPS、Inertia。启用联动后，HKCU\Software\Microsoft\Windows\CurrentVersion\Run 的 DragonPet.Link 保存本程序路径和 --watch 参数。关闭联动会删除当前路径对应的启动项。恢复默认只重置偏好，不清除整个注册表键。
- tools/Measure-DragonPet.ps1 是单独运行的可选性能记录工具，输出本机 CSV，不上传。提交日志或截图前请遮盖个人信息。

- 在“关于”中确认后，程序仅通过系统默认浏览器打开[公开反馈页](https://github.com/PaSso197/DragonPet-Feedback/issues/new/choose)。链接不附带设备信息、日志或聊天内容。浏览及提交反馈由 GitHub 处理，提交内容公开可见。

Local processing only. The optional feedback link opens GitHub in your browser without sending a diagnostic report. Issues are public. Accessible button names may contain personal text. Optional hooks receive event JSON locally. No built-in telemetry or chat upload. Preferences and the optional login entry are stored under the current Windows user. Review any reports before sharing.
