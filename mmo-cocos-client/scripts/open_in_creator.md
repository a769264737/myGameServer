# 快速接入已有 Cocos 工程

若 Creator 无法直接识别本目录，可：

1. Creator → **新建** → **Empty(2D)** → 保存到任意路径
2. 将 `mmo-cocos-client/assets/scripts` 整个复制到新项目的 `assets/scripts`
3. 在新项目 Canvas 上挂载 `GameApp.ts`
4. 按 README 启动服务端与网关后预览
