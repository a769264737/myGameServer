# myGame (monorepo)

| Path | Description |
|------|-------------|
| *(root)* | C++ MMO server, Web gateway, SDL `game-client` |
| `mmo-godot-client/` | Godot 4.6 client (TCP + Protobuf) |

## Quick start

```powershell
# Server (dev, no Mongo)
$env:MMO_SKIP_MONGO = "1"
.\scripts\start_server.ps1

# Godot client: open mmo-godot-client in Godot 4.6+, run main scene (F5)
# Or: .\scripts\open_godot_client.ps1
```

Remote: `https://github.com/a769264737/myGameServer.git`
