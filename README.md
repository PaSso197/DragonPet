# DragonPet 1.0 Beta 2 · Windows 11 x64

默认大小与复位大小均为初版的 200%，在 Windows 显示缩放 100% 下为 384 × 336 像素。Ctrl+Shift+F6 进入编辑，滚轮或加减按钮每次调整 10 个百分点，范围为初版的 50% 至 300%。Ctrl+Shift+F5 恢复默认大小并回到主屏任务栏上方。
## 使用
1. Ctrl+Shift+F9 退出旧版，把 DragonPet.exe 放在固定的本地目录，再双击。无需管理员权限或额外贴图。程序未签名。若不熟悉来源，可先审阅源码，在 Visual Studio 自行生成。
2. Ctrl+Shift+F6 或双击通知区域的龙娘图标进入编辑，拖动、滚轮缩放，点击“完成”恢复鼠标穿透。头顶空间不足时面板会放在下方。重复打开 EXE 会尝试显示设置。全屏时暂停绘制并隐藏两扇窗口。
3. 选择 30 或 60 FPS，默认 30。标题每秒更新一次成功提交的动画帧数，和显示器实际呈现的帧数可能有差异。拖动、暂停和隐藏期间不采样。帧率写入 HKCU\Software\DragonPet 的 FPS 值。
4. 右键托盘图标可复位或退出。Ctrl+Shift+F9 退出桌宠。Ctrl+Shift+F3 开关演示，F4 暂停动画，F5 复位，F2 测试眨眼，F8 固定前台客户端，后几个也需同时按 Ctrl+Shift。

## 客户端联动
默认关闭。打开面板点击“已关闭”并确认，程序在当前用户 HKCU\Software\Microsoft\Windows\CurrentVersion\Run 写入 DragonPet.Link，启动同一个 EXE 的 --watch 模式。登录时 Windows 会运行它。无需修改客户端。它在桌宠退出后继续等待，只负责进程联动，不绘图也不采集 UIA。联动开启时任务管理器可能看到两个同名进程，比较内存时请合计。
- 监听当前 Windows 会话中名为 ChatGPT.exe 或 Codex.exe 的桌面进程，排除能识别的命令行程序。进程改名、同名其他程序或残留同名子进程会影响判断。
- 每 1.5 秒检查。首次出现时启动桌宠。关闭窗口但仍有进程、最小化、隐藏、切换模式均不触发退出。连续两次检测不到两个客户端后退出桌宠。短于采样间隔的快速重启可能被视为同一次会话。
- 在客户端运行时手动退出桌宠，本轮不再自动启动。要立即恢复可再双击 EXE。没有客户端时手动打开仍可编辑，直至手动退出或下一次客户端完整启动退出。
- 关闭联动会删除这个登录项，监听进程在下一轮检查退出。要彻底停止，请先关闭联动，再退出桌宠。升级、移动或删除前也请先关联动。若原文件已删除，可在 Windows 启动应用中禁用对应项。登录项被系统禁用时请检查系统设置。
- 后台联动依据进程存在与否。原先 ChatGPT 在后台可能无法刷新忙闲状态的限制仍在。

## 实机验收
先关闭联动并开演示，观察键盘方向与 0.7.0 的手臂表现。分别选择两档并静置 10 秒记录 FPS 和资源占用。退出再启动检查帧率。打开联动，分别测试隐藏、关闭至托盘、完全退出、再次启动、两个客户端先后退出。关闭联动并退出，确认没有残留监听。建议在 Release x64 下测试。

## 构建与学习
Visual Studio 2022，v143，Windows SDK 和 C++ 桌面开发。打开 DragonPet.vcxproj 选择 Release x64，Ctrl+F5。资源已内嵌，无需 Node。若重制贴图，可在安装 sharp 的 Node 环境中运行 node Pack.cjs，之后重新生成。手臂、袖口和 Mix.h 还原到 0.7.0，24_Keyboard.png 保留 0.7.1 的方向。后发未调整。
- Panel.inl 负责控件和定位。FrameLoop.inl 用单次等待计时器和单调时钟计算下一帧，错过时跳过过期帧。Mix.h 接收时间而非帧号，切到 60 FPS 不会让敲键速度翻倍。
- Follow.h 保存客户端是否曾启动、连续缺席次数。Settings.cpp 管理当前用户设置、进程监听及启动。Tray.inl 提供托盘操作。Probe.cpp 是窗口消息与采样入口。
- Tests.cpp、MixTests.cpp、FollowTests.cpp 分别用 C++17 构建为独立测试，不参与主程序链接。MixTests 在本目录读取 atlas.bin。
- 发布 EXE 采用 MinGW-w64 GCC 14.2 静态链接，MinGW 分支的可选 hook JSON 处理使用 nlohmann/json 3.11.3。许可证见 Notices.txt。Visual Studio 分支沿用 Windows SDK 的 WinRT JSON。构建命令见 build-mingw.sh。
