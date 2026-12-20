# PwshClink

一个用 **C++17** 写的、面向 PowerShell 的 **Clink 风格交互式命令行**。

Clink 通过注入 `cmd.exe` 并替换输入行来提供 Readline 体验；PwshClink 采用另一种路线：它本身是一个 C++ 控制台程序，负责 **行编辑、历史、自动建议、补全、反向搜索**，同时启动一个持久的 PowerShell 子进程来执行命令。这样既保留了 PowerShell 的会话状态，又不需要向 `powershell.exe` / `pwsh.exe` 注入 DLL。

> 这是独立实现。没有复制 Clink 的 GPL 源码；功能设计受 Clink / GNU Readline 启发。

## 功能

- **持久历史**：默认写入 `%APPDATA%\PwshClink\history.txt`，跨会话保留
- **历史自动建议**：输入历史前缀时，以灰色显示后缀；在行尾按 `→` 接受
- **命令补全**：`Tab` 补全 PowerShell cmdlet / 别名 / 函数 / PATH 中的可执行文件
- **路径补全**：`Tab` 补全当前目录、相对路径和绝对路径
- **反向历史搜索**：`Ctrl+R`
- **常见编辑键**：Home/End、Ctrl+A/E、Ctrl+←/→、Ctrl+W、Ctrl+U/K、Backspace/Delete
- **多行输入**：`Shift+Enter` 继续下一行，`Enter` 执行
- **彩色提示符**：`PS <cwd>>`
- **输入语法着色**：命令亮蓝、参数/字符串内容橙色、引号粉色、`-...` 开关紫色、变量青色、运算符黄色、注释灰色、数字红色；支持 VT 时使用 24-bit 真彩色，否则回退到 16 色亮色；`--no-color` 可关闭
- **色彩配置 GUI**：`pwshclink-color.exe` 用 Dear ImGui + Direct3D 11 提供取色器、Preset 1 / Custom、实时预览和保存
- **内建元命令**：`:help`、`:history`、`:commands`、`:clear`、`:clear-history`、`:exit`
- **非交互模式**：`--exec`、`--plain`、`--complete`、`--list-commands`
- **无旁路脚本**：不需要修改 AutoRun / 注册表 / PowerShell profile

## 快速开始

### 构建

需要 MinGW-w64 g++（C++17）或兼容的 Visual Studio 工具链。色彩配置窗口依赖项目根目录的 `imgui/`（Dear ImGui，已作为 submodule 引入；克隆时请使用 `--recursive`，或运行 `git submodule update --init --recursive`）。仓库自带 `build.ps1`（使用 g++）：

```powershell
cd D:\agentWork\pwshclink
powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1
```

输出：

```text
build\pwshclink.exe
build\pwshclink-server.ps1
build\pwshclink-color.exe
```

### 启动

```powershell
.\build\pwshclink.exe
```

色彩配置窗口：

```powershell
.\build\pwshclink-color.exe
```

会自动优先寻找 `pwsh.exe`（PowerShell 7+），找不到时退回 `powershell.exe`（Windows PowerShell 5.1）。

### 命令行模式

```powershell
# 执行一条命令
.\build\pwshclink.exe --exec '$x=41; $x+1'

# 从 stdin 逐行执行
'$x=7' , 'Write-Output ($x*6)' | .\build\pwshclink.exe --plain

# 只看补全候选
.\build\pwshclink.exe --complete 'Get-Ch'
.\build\pwshclink.exe --complete '.\src\ed'

# 列出所有可用于补全的命令名
.\build\pwshclink.exe --list-commands
```

## 色彩配置

- 默认配置：`%APPDATA%\PwshClink\colors.ini`
- 也可用 `--colors <file>` 指定；环境变量 `PWSHCLINK_COLORS` 同样有效
- **Preset 1** 是当前默认的 Clink 亮色方案；选择 **Custom** 或编辑任一颜色后会自动切换到自定义
- 窗口里提供每种语法角色的取色器，底部实时预览 `git commit "init0"`、`dsh --version` 和 `npm view ...`
- 点击 **Save** 后重启 `pwshclink.exe` 生效；**Reload** 重新读取文件，**Reset Preset 1** 恢复默认
- 控制台程序启动时读取同一份配置；支持 VT 时使用 24-bit 真彩色

## 交互按键

| 按键 | 行为 |
| --- | --- |
| `Tab` | 补全命令或路径；多候选时显示列表 |
| `↑` / `↓` | 上一条 / 下一条历史 |
| `Ctrl+R` | 反向搜索历史；`Enter` 接受当前匹配，`Esc` 退出 |
| 行尾 `→` | 接受历史自动建议 |
| `Shift+Enter` | 换行继续输入（提示符变为 `>> `） |
| `Ctrl+C` | 取消当前行 |
| 空行 `Ctrl+D` | 退出 |
| `Ctrl+L` | 清屏 |
| `Ctrl+A` / `Ctrl+E` | 行首 / 行尾 |
| `Ctrl+←` / `Ctrl+→` | 按词移动 |
| `Ctrl+W` | 删除前一个词 |
| `Ctrl+U` / `Ctrl+K` | 删除光标前 / 后内容 |

## 工作原理

```text
pwshclink.exe (C++ 控制台)
  ├─ 终端输入：ReadConsoleInputW，自己实现行编辑和重绘
  ├─ 历史：HISTORY 文件
  ├─ 补全：命令名索引 + FindFirstFileW 路径枚举
  └─ PowerShellHost
       ├─ CreateProcessW 启动 powershell.exe / pwsh.exe
       ├─ stdin：4 字节小端长度 + UTF-8 PowerShell 代码
       └─ stdout：UTF-8 文本行 + 以 0x1E 开头的控制行
            ├─ 0x1E PWSHCLINK:READY
            ├─ 0x1E PWSHCLINK:PWD<TAB><path>
            └─ 0x1E PWSHCLINK:DONE
```

PowerShell 侧由 `scripts/pwshclink-server.ps1` 负责：

1. 读取长度前缀的 UTF-8 命令；
2. 用 `Invoke-Expression` 在当前 PowerShell 会话作用域中执行，保持变量、函数、当前目录；
3. 把输出格式化成文本行写回；
4. 写回当前目录标记，供 C++ 提示符使用；
5. 响应 `__PWSHCLINK_COMMANDS__` 请求，返回命令补全列表。

这样 `$x = 41` 之后再执行 `$x + 1` 仍然得到 `42`，`cd` 也会更新提示符。

## 与 Clink 的差异（v0.1）

这是 v0.1，重点是把“输入体验 + 主机执行”跑通，不包含 Clink 的全部能力：

- **不是注入式**：没有 DLL 注入，不能增强已经打开的 `cmd.exe`；启动的是独立的 `pwshclink.exe`。
- **不运行 PowerShell profile**：宿主使用 `-NoProfile`，这样启动快且不会被 profile 输出污染；需要时可执行 `Import-Module` / 手动加载。
- **无 Lua 脚本**：Clink 的 Lua API / 颜色脚本 / 自定义匹配器未实现。
- **语法着色是词法级**：按命令/参数/字符串/变量/开关/注释/数字做输入着色，但不是完整 PowerShell AST 解析；here-string、复杂子表达式和跨行脚本的着色有限。
- **参数补全**：目前补全命令名和路径，不解析 `Get-ChildItem -<Tab>` 的参数名。
- **交互式全屏程序受限**：子进程的 stdin 是协议管道，`vim` / `less` / 交互式 `Read-Host` 这类程序不能正常工作；普通命令、管道、脚本和大多数 cmdlet 可以。
- **输出是格式化文本**：通过 `Out-String` 转发，不是原生交互式对象流；颜色/表格按文本输出。
- **CJK 光标宽度**：使用近似 East Asian width；复杂组合字符/emoji 可能偏移。
- **历史搜索**：`Ctrl+R` 是子串搜索；未实现 Clink 的完整增量搜索 UI。

## 测试

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\smoke.ps1
```

已手工验证：

- Windows PowerShell 5.1：`$x=41; $x+1` → `42`
- 多行 `for(...){...}` 在同一个会话执行
- `Get-Item` 的错误文本正确显示
- `Ctrl+R` / Tab / 历史在 ConPTY 测试环境中可用
- 相对路径补全（如 `.\src\ed`）返回 `.\src\editor.cpp`、`.\src\editor.h`
- 历史文件跨进程持久化（`Get-Date` 写入 `conpty-history.txt`）

`tests/conpty_smoke.cpp` 是一个可选的 ConPTY 测试夹具，用于在无真实终端时验证交互式输入；它不属于主程序构建。

## 文件

```text
pwshclink\
├─ src\                 C++ 源码
│  ├─ main.cpp           CLI、交互循环
│  ├─ editor.cpp/.h     行编辑、历史导航、自动建议、补全、反向搜索
│  ├─ syntax.cpp/.h     输入词法着色
│  ├─ colors.cpp/.h     色彩方案、预设与 INI 读写
│  ├─ color_gui.cpp     Dear ImGui 色彩配置窗口
│  ├─ shell.cpp/.h      PowerShell 子进程 + 协议
│  ├─ completion.cpp/.h 命令/路径补全
│  ├─ history.cpp/.h    历史文件
│  └─ util.cpp/.h       UTF-8、控制台、列宽等
├─ scripts\
│  └─ pwshclink-server.ps1
├─ tests\
│  ├─ smoke.ps1
│  └─ conpty_smoke.cpp
├─ build.ps1
├─ build.cmd
├─ run.cmd
├─ run-color.cmd
├─ imgui\               Dear ImGui git submodule
└─ LICENSE
```

## 许可

MIT。见 [LICENSE](LICENSE)。

Clink 本身是 GPL-3.0；本项目是独立的 C++ 实现，仅参考其公开的产品理念与 Readline/Clink 的交互习惯。
