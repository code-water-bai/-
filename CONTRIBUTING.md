# 协作开发约定

本仓库用于小组共同开发「小区物业管理系统」。目标：**main 分支始终可运行，所有改动通过合并请求（Pull Request）进入 main**。

## 1. 第一次加入项目

```bash
# 克隆（SSH 方式，需先把本机公钥加到 GitHub → Settings → SSH and GPG keys）
git clone git@github.com:code-water-bai/-.git
cd -

# 配置提交身份（每人改成自己的）
git config user.name "你的名字"
git config user.email "你的邮箱"

# Windows 下让中文路径正常显示
git config core.quotepath false

# 拉取时默认使用 rebase，历史更干净
git config pull.rebase true
```

> 若不使用 SSH，可以把地址换成 `https://github.com/code-water-bai/-.git`，但每次推送需验证身份；推荐使用 SSH。

## 2. 分支策略

| 分支 | 用途 | 规则 |
|---|---|---|
| `main` | 稳定主线，随时可编译运行 | 禁止直接 push，只允许通过 PR 合并 |
| `feature/模块名` | 新功能，例如 `feature/fee-manager` | 从 main 创建，做完开 PR |
| `fix/问题描述` | 修 bug，例如 `fix/login-crash` | 从 main 创建，做完开 PR |
| `docs/说明` | 文档改动 | 从 main 创建，做完开 PR |

建议按 README 第 5 节的模块分工：一个人负责 1～2 个模块，尽量不跨模块改同一文件；确需改动时先在群里说明。

## 3. 日常开发循环（每次开工都做）

```bash
git switch main
git pull --rebase origin main          # 先同步别人最新改动
git switch -c feature/你的模块          # 从最新 main 建分支

# ……写代码……

git status                             # 看改了哪些文件
git add src/fee_manager.cpp src/fee_manager.h
git commit -m "feat: 增加欠费统计接口"
git push -u origin feature/你的模块
```

然后在 GitHub 仓库页面点 **Compare & pull request**，目标分支选 `main`，写明改了什么、怎么验证，请求队友 review 后合并。合并后清理本地分支：

```bash
git switch main
git pull
git branch -d feature/你的模块
```

## 4. 提交信息规范

格式：`类型: 简短说明`

- `feat:` 新功能
- `fix:` 修 bug
- `docs:` 文档
- `refactor:` 重构（不改变行为）
- `test:` 测试
- `chore:` 构建、配置等杂项

例：`fix: 修正住户缴费后预付款为负的问题`。避免 `update`、`修改代码` 这类无法追溯的提交信息。

## 5. 遇到冲突怎么办

冲突通常发生在两个人改了同一个文件的同一段代码。**不要强推覆盖别人**。

```bash
git pull --rebase origin main
# 若提示冲突：打开冲突文件，手动留下正确内容，删掉 <<<<<<< / ======= / >>>>>>> 标记
git add 冲突文件
git rebase --continue
# 改乱了想放弃：git rebase --abort，回到干净状态重来
```

处理完再 push 自己的分支。若拿不准，先把冲突文件保留，找队友一起确认。

## 6. 本项目的特殊注意事项

- `data/` 和 `build/` 已在 `.gitignore` 中：程序首次运行会自动生成演示数据，各人本地数据互不影响，**不要把本地数据文件强制加进仓库**。
- `third_party/httplib.h` 是第三方单头文件库，除非升级版本，不要改动。
- 修改 Web API（`src/web_server.cpp`）时，如果接口字段或路径变了，必须同步修改 `web/app.js`。
- 提交前用 `powershell -ExecutionPolicy Bypass -File .\build.ps1` 编译一次，确认能过编译再开 PR。
- 若新增模块，在 `CMakeLists.txt` 和 `build.ps1` 里同步加入源文件。

## 7. GitHub 端需要做的设置（一次性，管理员操作）

1. **添加协作者**：仓库页面 → `Settings` → `Collaborators` → `Add people`，把组员加进来（组员需要有 GitHub 账号）。
2. **保护 main 分支**：`Settings` → `Branches` → `Add branch protection rule`，Branch name pattern 填 `main`，勾选：
   - `Require a pull request before merging`（建议至少 1 人 approve）
   - `Do not allow bypassing the above settings`
   - `Block force pushes`
3. **确认仓库可见性**：当前仓库是公开的。如果课程作业不希望公开，到 `Settings` → `General` → `Danger Zone` 改成 Private。
4. **每人添加 SSH 公钥**：各自 `Settings` → `SSH and GPG keys` → `New SSH key`，把本机 `~/.ssh/id_rsa.pub` 内容贴进去。

## 8. 常用命令速查

```bash
git status                       # 当前状态
git log --oneline --graph        # 提交历史
git diff                         # 未暂存的改动
git switch -c feature/xxx        # 新建并切换分支
git restore 文件名               # 丢弃未暂存的修改
git fetch origin                 # 只拉取远端信息，不改工作区
git pull --rebase origin main    # 同步主线
git push -u origin 分支名         # 推送并建立追踪
```
