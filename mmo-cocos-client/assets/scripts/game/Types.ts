export interface PlayerState {
    user_id: number;
    x: number;
    y: number;
    floor: number;
    name: string;
    hp: number;
    atk: number;
    def: number;
    level: number;
    exp: number;
    has_key: boolean;
    move_time_limit_ms?: number;
}

export interface MapObject {
    x: number;
    y: number;
    floor: number;
    type: string;
    monster_name?: string;
    monster_hp?: number;
    monster_atk?: number;
    monster_def?: number;
    monster_level?: number;
    monster_exp?: number;
}

export interface BattleOrbPos {
    x: number;
    y: number;
}

export interface BattleState {
    floor: number;
    monster_x: number;
    monster_y: number;
    monster_name: string;
    monster_hp: number;
    monster_atk: number;
    monster_def: number;
    monster_level: number;
    monster_exp: number;
    player_hp: number;
    player_atk: number;
    player_def: number;
    board_width: number;
    board_height: number;
    board_orbs: number[];
    move_time_limit_ms: number;
    monster_hp_max?: number;
    player_hp_max?: number;
    deadline_ms?: number;
}
