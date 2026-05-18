# myGame (monorepo)

| Path | Description |
|------|-------------|
| *(root)* | C++ MMO server, Web gateway, SDL `game-client` |
| `mmo-cocos-client/` | Cocos Creator 3.8 client (native TCP) |

## Quick start

```powershell
# Server (dev, no Mongo)
$env:MMO_SKIP_MONGO = "1"
.\scripts\start_server.ps1

# Cocos: open `mmo-cocos-client` in Creator 3.8.8, build Windows native
```

Remote: `https://github.com/a769264737/myGameServer.git`
