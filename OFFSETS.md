q# OFFSETS — ROB RUN (final, verified from full Il2CppDumper dump)

Generated with Il2CppDumper v6.7.46-lxraa.1 (metadata v39) from the shipped
GameAssembly.dll + global-metadata.dat. Source dump in `dumpout/`.

## Chain (all field offsets from the dump; root static from NinjaTeam)
```
unityEntry   = *(GameAssembly + 0x81B7148)   // static -> UnityEntry (MonoBehaviour)
game         = *(unityEntry + 0x28)          // UnityEntry._game -> Game
gameModel    = *(game + 0xD8)                // Game.GameModel (backing field) -> GameModel
battleModel  = *(gameModel + 0x10)           // GameModel._battleModel -> BattleModel
entities     = *(battleModel + 0x90)         // BattleModel.BattleEntitiesModel
camera       = *(battleModel + 0x358)        // BattleModel.BattleCameraModel
rotInput     = *(battleModel + 0x40)         // BattleModel.PlayerRotationInput (yaw/pitch @0x10/0x14)
aimTarget    = *(battleModel + 0x198)        // BattleModel.AimTargetModel (CharacterId 0x10, Type 0x14)
slots        = *(battleModel + 0x4D0)        // BattleModel.BattleCharacterSlotsModel
worldEnt     = *(battleModel + 0x518)        // BattleModel.WorldEntitiesModel
```

## Characters
`BattleEntitiesModel._models` (0x50) is a `Dictionary<int, IEntityModel>` — NOT a List.
```
dict    = *(entities + 0x50)
entries = *(dict + 0x18)      // Entry[] 
count   = *(int*)(dict + 0x20)
// Entry { hashCode 0x0, next 0x4, key 0x8, value 0x10 }, stride 0x18
// value = IEntityModel*; filter by klass name == "BattleCharacterModel"
```
`BattleCharacterModel`:
```
Id              0x38   (int)
Transform       0x58   (ITransformModel — authoritative/local)
ReplicatedTransform 0x60  (CharacterReplicatedTransformModel — remote/interpolated)
IsDead          0xF0   (IPrimitiveModel<bool>)
Role            0x208  (IPrimitiveModel<PlayerRoleDescription>)
```
Position (remote):
```
repl     = *(char + 0x60)
posData  = *(repl + 0x10)     // CharacterReplicatedTransformModel._position (IPrimitiveData<Vector3>)
pos      = *(Vector3*)(posData + 0x18)   // PrimitiveData<T>._value  (klass 0x0, monitor 0x8, _serializer 0x10, _value 0x18)
```
Position (authoritative/local), via `Transform` (0x58):
```
TransformModel._x/_y/_z = 0x10/0x18/0x20  (IPrimitiveData<float> -> value @0x18)
```

## Role / team
```
roleModel = *(char + 0x208)            // PrimitiveModel<PlayerRoleDescription>
roleData  = *(roleModel + 0x10)        // PrimitiveModel._data
role      = *(roleData + 0x18)         // PrimitiveData._value -> PlayerRoleDescription*
roleIndex = *(int*)(role + 0x18)       // EnumItem._Index  (robber/police/civilian)
```

## Camera — `BattleCameraModel` (direct vectors, no matrix needed)
```
Position      0x10  (Vector3)
Orientation   0x1C  (Quaternion)
LookAtCameraOrientation 0x2C
Forward       0x3C  (Vector3)
Right         0x48  (Vector3)
Up            0x54  (Vector3)
DistanceToFollowTarget 0x60
```
Projection is manual: `focal = (H/2)/tan(vfov/2)`, then `sx = W/2 + (dot(p-pos,right)/dot(p-pos,forward))*focal`,
`sy = H/2 - (dot(p-pos,up)/dot(p-pos,forward))*focal`. Vertical FOV defaults to 60 (CameraState.FieldOfView @0xB0 if reachable).

## Aimbot
- Screen-space mouse: crosshair -> nearest projected target (already implemented).
- Cleaner alternative (view-angle write): `PlayerRotationInputModel._yaw 0x10 / _pitch 0x14`,
  or `PlayerRotationInputModel.SetRotation @ 0xC4A800` (GameAssembly RVA).

## Tuning / to-verify live
1. Root 0x81B7148 resolves to UnityEntry (source: NinjaTeam "world" static — one assumption).
2. Vertical FOV (default 60).
3. Forward-sign / handedness of the manual projection (flip if mirrored).
4. Role index mapping (robber/police/civilian) for team filtering.
