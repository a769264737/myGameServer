# MMO Godot Client

## 家园场景

登录成功后默认进入 **大房子** 场景（`scenes/home/house_panel.tscn`），不再直接进入网格地图。

- 首次进入该账号会随机获得一只猫，十项属性（火/水/木/土/光/暗/生命/敏捷/恢复/防御）各为 **1–3**，存档在 `user://home_cats.json`
- **敏捷**：不参与盘面；**1 点 = 单回合转珠 1 秒**（首次按下珠子开始倒计时，到时自动提交路径）
- 战斗珠子 ID：`1火焰 2水滴 3绿叶 4岩石 5太阳 6月亮 7恢复(粉) 8盾牌`；**生命值**仅为角色/猫咪属性，**不会出现在盘面**
- 消除盾牌珠获得本回合护盾；怪物反击时**先扣护盾再扣生命**（见 `battle_service` / `BattleResolveNtf` 字段 15–17）
- 猫会在屋内地板与平台上自由走动、随机跳跃
- 点击 **外出地图** 可切换到原来的大厅地图与战斗玩法

Godot **4.6.2** �ͻ��ˣ��Խ� `myGameServer`������ 4.6.2 �򿪱�Ŀ¼�������� 4.2/4.3 �ɰ�򿪺��ٱ��湤�̣���

## Ĭ��ģʽ��TCP + Protobuf��ֱ����

- ���� `127.0.0.1:5000`��**����Ҫ** `ws_gateway`
- �����`4 �ֽڴ�˳��� + protobuf Envelope`���� Cocos ԭ�� / �����һ�£�
- Э��ʵ�֣�`scripts/net/proto/`���� GDScript���޲����

## ��ѡģʽ��WebSocket JSON

��¼����ȡ����ѡ **��TCP + Protobuf ֱ����**����д `ws://127.0.0.1:5001`���������� `ws_gateway`��

## ����

```powershell
# ���� mmo_server��TCP ģʽ��
.\START_SERVER.bat

# ���� WebSocket JSON��ʹ������ջ���� gateway��
.\scripts\start_dev_stack.ps1
```

�� **Godot 4.6.2** �� `project.godot` �� **F5**���״δ�����ʾ�������̣�ѡ��ȷ�ϡ����ɣ���

```powershell
# ��ѡ�����û���������һ�������༭��
$env:GODOT_EXE = "C:\path\to\Godot_v4.6.2-stable_win64.exe"
.\scripts\open_godot_client.ps1
```

Ĭ���˺ţ�`test` / `123456`

## �����ṹ�����ڱ༭���и� UI��

| ���� | ˵�� |
|------|------|
| `scenes/main.tscn` | ������������ `main_ui.gd` |
| `scenes/login/login_panel.tscn` | ��¼ / �������� |
| `scenes/hall/hall_panel.tscn` | ��������ͼ����־������� |
| `scenes/map/map_view.tscn` | ��ͼ���� |
| `scenes/battle/battle_panel.tscn` | ����ս����� |

## �ű�

| ·�� | ˵�� |
|------|------|
| `scripts/net/tcp_transport.gd` | TCP �շ� |
| `scripts/net/packet_codec.gd` | ����ǰ׺֡ |
| `scripts/net/proto/proto_messages.gd` | Protobuf ����� |
| `scripts/net/game_client.gd` | ��¼ / �ƶ� / ս�� |
| `scripts/game/` | `GameState`��`MapLogic` |

## �����ų�

**Unicode parsing error / Failed loading resource���ű��޷����أ�**

Godot Ҫ������ `.gd`��`.tscn` Ϊ **UTF-8**���� GBK/ANSI�������ü��±��������༭������� GBK������� `Invalid UTF-8 leading byte` ������ `main_ui.gd` �ȼ���ʧ�ܡ�

- �� Godot ���ýű��༭���и������İ��ȫ��
- ���� VS Code / Cursor ����ʱѡ�� **UTF-8**����Ҫѡ GBK/GB2312����
- �޸���ɾ�� `mmo-godot-client/.godot` �����´򿪹��̡�
- ���ڲֿ��Ŀ¼���У�`.\scripts\fix_godot_utf8.ps1`
- ��Ŀ¼������ `.vscode/settings.json` ǿ�� UTF-8��**��Ҫ�� Windows ���±�**�� `.gd` �ļ���

������ `Failed to load script ... Invalid data`���Ǳ������⣩��

1. **�ر� Godot**��ɾ�� `mmo-godot-client/.godot` �ļ��У����� 4.6.2 ���´򿪹��̡�
2. **��Ŀ �� ���¼��ص�ǰ��Ŀ** ���ٰ� F5��

## �� Cocos �Ա�

| �� | Godot | Cocos ������ |
|----|-------|--------------|
| ���� | TCP+Protobuf��Ĭ�ϣ� | ԭ�� TCP+Protobuf |
| ���� | Ҳ���� WS JSON | �༭�� WS JSON |
