# 上传代码到 Gitee 或 GitHub 仓库指南

## 前置准备

### 1. 创建远程仓库

#### 在 Gitee 上创建仓库：
1. 登录 [Gitee](https://gitee.com)
2. 点击右上角 "+" → "新建仓库"
3. 填写仓库名称（例如：`RemoteControlSystem_V2`）
4. 选择"私有"或"公开"
5. **不要**初始化 README、.gitignore 或 License（因为本地已有代码）
6. 点击"创建"

#### 在 GitHub 上创建仓库：
1. 登录 [GitHub](https://github.com)
2. 点击右上角 "+" → "New repository"
3. 填写仓库名称（例如：`RemoteControlSystem_V2`）
4. 选择"Private"或"Public"
5. **不要**勾选 "Add a README file"、"Add .gitignore"、"Choose a license"
6. 点击"Create repository"

### 2. 获取仓库地址

创建完成后，你会看到仓库地址，格式如下：
- **Gitee**: `https://gitee.com/你的用户名/RemoteControlSystem_V2.git`
- **GitHub**: `https://github.com/你的用户名/RemoteControlSystem_V2.git`

或者使用 SSH 地址（如果已配置 SSH 密钥）：
- **Gitee**: `git@gitee.com:你的用户名/RemoteControlSystem_V2.git`
- **GitHub**: `git@github.com:你的用户名/RemoteControlSystem_V2.git`

---

## 步骤 1：提交本地修改

在项目根目录执行以下命令：

```bash
# 查看当前修改状态
git status

# 添加所有修改的文件（或指定文件）
git add .

# 或者只添加特定文件
# git add config/users.db resources/qml.qrc

# 提交修改
git commit -m "更新配置文件和资源文件"
```

---

## 步骤 2：添加远程仓库

### 方式 A：使用 HTTPS（推荐新手）

#### 添加 Gitee 远程仓库：
```bash
git remote add origin https://gitee.com/你的用户名/RemoteControlSystem_V2.git
```

#### 添加 GitHub 远程仓库：
```bash
git remote add origin https://github.com/你的用户名/RemoteControlSystem_V2.git
```

### 方式 B：同时添加两个远程仓库

如果你想同时推送到 Gitee 和 GitHub：

```bash
# 添加 Gitee 远程仓库
git remote add gitee https://gitee.com/你的用户名/RemoteControlSystem_V2.git

# 添加 GitHub 远程仓库
git remote add github https://github.com/你的用户名/RemoteControlSystem_V2.git
```

### 验证远程仓库配置：
```bash
git remote -v
```

应该能看到你添加的远程仓库地址。

---

## 步骤 3：推送代码

### 如果只添加了一个远程仓库（origin）：

```bash
# 推送当前分支到远程仓库
git push -u origin feature/3d-mapping-throttle

# 或者推送到 master 分支
git checkout master
git push -u origin master
```

### 如果添加了两个远程仓库：

```bash
# 推送到 Gitee
git push -u gitee feature/3d-mapping-throttle

# 推送到 GitHub
git push -u github feature/3d-mapping-throttle
```

**注意**：
- `-u` 参数会设置上游分支，之后可以直接使用 `git push`
- 首次推送需要输入用户名和密码（或访问令牌）

---

## 步骤 4：身份验证

### HTTPS 方式认证：

#### Gitee：
- 用户名：你的 Gitee 用户名
- 密码：**不是登录密码**，而是需要使用"个人访问令牌"
  - 设置路径：Gitee → 设置 → 安全设置 → 私人令牌 → 生成新令牌
  - 权限选择：`projects`（仓库权限）

#### GitHub：
- 用户名：你的 GitHub 用户名
- 密码：需要使用"Personal Access Token"
  - 设置路径：GitHub → Settings → Developer settings → Personal access tokens → Tokens (classic) → Generate new token
  - 权限选择：`repo`（完整仓库权限）

### SSH 方式认证（推荐，免密推送）：

#### 1. 检查是否已有 SSH 密钥：
```bash
ls -al ~/.ssh
```

#### 2. 如果没有，生成 SSH 密钥：
```bash
ssh-keygen -t ed25519 -C "your_email@example.com"
# 按回车使用默认路径，可以设置密码或留空
```

#### 3. 查看公钥内容：
```bash
cat ~/.ssh/id_ed25519.pub
```

#### 4. 添加到 Gitee：
- Gitee → 设置 → SSH 公钥 → 添加公钥
- 粘贴公钥内容，保存

#### 5. 添加到 GitHub：
- GitHub → Settings → SSH and GPG keys → New SSH key
- 粘贴公钥内容，保存

#### 6. 测试连接：
```bash
# 测试 Gitee
ssh -T git@gitee.com

# 测试 GitHub
ssh -T git@github.com
```

#### 7. 使用 SSH 地址添加远程仓库：
```bash
# 删除之前的 HTTPS 远程仓库
git remote remove origin

# 使用 SSH 地址添加
git remote add origin git@gitee.com:你的用户名/RemoteControlSystem_V2.git
# 或
git remote add origin git@github.com:你的用户名/RemoteControlSystem_V2.git
```

---

## 常见问题

### 1. 推送时提示 "remote: [Gitee] Incorrect username or password"
- 检查是否使用了个人访问令牌而不是密码
- 确认用户名和令牌正确

### 2. 推送时提示 "Permission denied"
- 检查 SSH 密钥是否正确添加
- 确认远程仓库地址正确

### 3. 推送时提示 "Updates were rejected"
- 远程仓库有本地没有的提交（可能是创建仓库时初始化了文件）
- 解决方法：
```bash
# 先拉取远程代码
git pull origin master --allow-unrelated-histories

# 解决冲突后再次推送
git push origin master
```

### 4. 想切换远程仓库地址
```bash
# 查看当前远程仓库
git remote -v

# 修改远程仓库地址
git remote set-url origin 新的仓库地址

# 或删除后重新添加
git remote remove origin
git remote add origin 新的仓库地址
```

---

## 快速命令参考

```bash
# 查看状态
git status

# 添加文件
git add .

# 提交
git commit -m "提交说明"

# 查看远程仓库
git remote -v

# 添加远程仓库
git remote add origin 仓库地址

# 推送代码
git push -u origin 分支名

# 拉取代码
git pull origin 分支名
```

---

## 推荐工作流程

1. **日常开发**：
   ```bash
   git add .
   git commit -m "功能描述"
   git push
   ```

2. **创建新功能分支**：
   ```bash
   git checkout -b feature/新功能名
   # 开发...
   git add .
   git commit -m "新功能"
   git push -u origin feature/新功能名
   ```

3. **同步远程更新**：
   ```bash
   git pull origin master
   ```
