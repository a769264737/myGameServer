# WebSocket Gateway (H5 -> TCP 5000)

这个网关用于把浏览器 WebSocket 消息转发到 MMO TCP 服务器。

## 1) 安装并启动

```bash
cd /root/myMMoServer/web/ws_gateway
npm install
TCP_HOST=127.0.0.1 TCP_PORT=5000 WS_PORT=5001 npm start
```

如果网关和 `mmo_server` 在同一台 ECS，`TCP_HOST=127.0.0.1` 即可。

## 2) 阿里云放行端口

除了 5000，请额外放行 `5001/TCP`（给浏览器连接网关）。

## 3) 打开 H5 页面

打开：

`/root/myMMoServer/web/frame_sync_tester.html`

把 WebSocket 地址填成：

`ws://8.148.183.133:5001`

然后点击连接，发送一帧或开启 10FPS 连发。

## 4) 消息映射

- H5 发送：
  - `msg_id=3` -> `FrameInputReq`
  - `msg_id=1` -> `HeartbeatReq`
- 服务器返回：
  - `msg_id=4` -> `FrameUpdateNtf`
  - `msg_id=2` -> `HeartbeatRsp`
