# MMO Cocos 游戏客户端（跨平台）

使用 **Cocos Creator 3.8.8** 开发的正式游戏客户端，通过原生 **TCP + Protobuf** 直连 `mmo_server`，不依赖浏览器或 WebSocket 网关。

## 架构

```
Cocos TypeScript (GameApp / GameClient)
        ↓ PacketCodec + protobufjs
   MmoTcp (JSB 原生插件)
        ↓ TCP :5000
     mmo_server
```

| 平台 | 运行方式 |
|------|----------|
| Windows / macOS / Linux | Creator → **构建发布** → 原生桌面包 |
| Android / iOS | Creator → 构建发布 → 真机/模拟器 |
| 编辑器预览 | 仅 UI 调试；**无 TCP 插件**，需构建原生包才能联网 |

## 环境

- [Cocos Creator 3.8.8](https://www.cocos.com/creator-download)
- 已编译并运行的 `myGameServer`（`mmo_server` 监听 `5000`）
- Node.js（生成 proto、安装 `protobufjs`）

## 首次设置

1. 用 Creator **3.8.8** 打开本目录 `mmo-cocos-client`
2. 安装脚本依赖：

```powershell
cd mmo-cocos-client
npm install
```

3. 若修改了服务端 `messages.proto`，重新生成：

```powershell
.\tools\gen_proto.ps1
```

4. 打开场景 `assets/Main.scene`，运行前确认 `GameEntry` 会自动挂载 `GameApp`（无需手动 Add Component）

## 构建原生包（必做才能联网）

1. 菜单 **项目 → 构建发布**
2. 选择平台：**Windows** / **Android** / **iOS** / **Mac**
3. 首次构建会合并 `native/engine/common` 下的 **MmoTcp** 插件
4. 构建完成后点击 **运行**，或在输出目录运行可执行文件 / 安装 APK

### 启动服务器

```powershell
cd ..\myGameServer
$env:MMO_SKIP_MONGO = "1"
.\scripts\start_server.ps1
```

### 游戏内操作

- **登录**：填写服务器 IP、端口（默认 `127.0.0.1:5000`）、账号密码 → 连接 → 登录
- **地图**：WASD 或方向键移动；设置昵称；遇怪进入战斗
- **战斗**：鼠标连线消除，Enter 提交

## 目录说明

| 路径 | 说明 |
|------|------|
| `assets/scripts/net/GameClient.ts` | 网络与协议分发 |
| `assets/scripts/net/NativeTcpTransport.ts` | 原生 TCP 封装 |
| `assets/scripts/proto/messages_pb.js` | 由 proto 生成的消息类 |
| `native/engine/common/Classes/` | C++ TCP 插件（sebind） |

## 常见问题

**预览提示「原生 TCP 不可用」**  
编辑器内没有 JSB，请 **构建 Windows/Android 等原生目标** 后再运行。

**连接失败**  
确认 `mmo_server` 已启动，防火墙放行 5000 端口；真机调试时 IP 填电脑局域网地址。

**WebGL2 报错**（`This device does not support WebGL2`）  
编辑器会先尝试 WebGL2 再回退，此提示通常可忽略。项目已关闭 WebGL2；若伴随脚本报错，请删除项目下的 `temp` 和 `library` 文件夹后重新用 Creator 3.8.8 打开。

**`Cannot read properties of undefined (reading 'fromJSON')`**  
说明 protobuf 运行时未加载。请确认存在 `assets/scripts/proto/lib/pb.js`（没有则运行 `.\tools\gen_proto.ps1`），然后删除 `library`、`temp` 后重开 Creator。

**`Cannot find module './lib/pb.js'` / `Cannot find module './pb.js'`**  
不要用 `require()` 加载 pb。已改为 `import protobuf from './lib/pb.js'`。请删除 `library`、`temp` 后重开；确认存在 `assets/scripts/proto/lib/protobuf-shim.ts` 时应删掉（已废弃）。

**`Unexpected export statement in CJS module`**  
说明加载了带 `export` 的旧文件。只保留 `pb.js`（纯 `module.exports`），并清缓存。

**`找不到模块 protobufjs/minimal` / `Unexpected import statement in CJS`**  
不要使用 `messages.mjs` / `messages_pb.js`。协议使用 `messages.json` + `ProtoRegistry.ts` + `pb.js`。

## 与 web 测试页关系

`myGameServer/web/frame_sync_tester.html` 与 `ws_gateway` 仅作服务端调试，**正式游玩请用本 Cocos 客户端**。
