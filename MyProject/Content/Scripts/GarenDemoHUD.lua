-- Native, click-through HUD for GarenDemo. CreateWidget keeps the player's script context.
-- 위젯 에셋은 Setup/Tools/GenerateGarenHUD.ps1이 만든다 (이름을 바꾸면 양쪽을 같이 고친다).
return function(Ctx)
local HUD = {}
local Skills = { "Q", "W", "E", "R", "D", "F" }

function HUD.Destroy(S)
	if S.HUDWidget and S.HUDWidget:IsValid() then
		S.HUDWidget:Destroy()
	end
	S.HUDWidget = nil
	S.HUDRefs = nil
	S.HUDText = nil
	S.HUDNextUpdate = nil
end

function HUD.Create(S)
	HUD.Destroy(S)
	local Widget = Ctx.CreateWidget("Content/UI/GarenDemo/GarenDemoHUD.widget")
	if Widget == nil then
		print("[GarenDemo] HUD asset could not be loaded.")
		return
	end
	S.HUDWidget = Widget
	S.HUDRefs = {}
	S.HUDText = {}
	Widget:AddToViewport(20)
end

local function Find(S, Name)
	local Ref = S.HUDRefs[Name]
	if Ref == nil then
		Ref = S.HUDWidget:Find(Name)
		assert(Ref, "[GarenDemo] HUD widget missing: " .. Name)
		S.HUDRefs[Name] = Ref
	end
	return Ref
end

local function Text(S, Name, Value)
	if S.HUDText[Name] ~= Value then
		Find(S, Name):SetText(Value)
		S.HUDText[Name] = Value
	end
end

local function Value(Team, Name, Default)
	return Ctx.GetGameValue("GarenDemo." .. Team .. "." .. Name, Default)
end

-- C: GarenDemoChampion 객체 (플레이어 가렌)
function HUD.Update(S, C)
	if S.HUDWidget == nil or not S.HUDWidget:IsValid() then return end
	local Now = C.Now()
	if Now < (S.HUDNextUpdate or 0) then return end
	S.HUDNextUpdate = Now + 0.05

	-- 쿨타임은 게임 수치를 그대로 써서, 쿨타임을 바꿔도 채움 비율이 맞는다.
	for _, Key in ipairs(Skills) do
		local Remaining = C.Cooldown(Key)
		local Cover = C.IsDead() and 1 or math.min(1, Remaining / C.Stats.Cooldowns[Key])
		Find(S, Key .. "Cooldown"):SetPercent(Cover)
		Text(S, Key .. "Timer", Remaining > 0 and tostring(math.ceil(Remaining)) or "")
	end
	local QActive = C.QEmpowered()
	Find(S, "QActive"):SetPercent(QActive and 1 or 0)
	Find(S, "WActive"):SetPercent(C.WActive() and 1 or 0)
	Find(S, "EActive"):SetPercent(C.IsSpinning() and 1 or 0)
	Text(S, "MoveStat", string.format("이동 속도  %d", math.floor((S.CurrentMoveSpeed or C.Stats.MoveSpeed) / C.Stats.Scale + 0.5)))
	Text(S, "KDAStat", string.format("처치 %d / 사망 %d", Value("Blue", "Kills", 0), Value("Blue", "Deaths", 0)))
	Text(S, "GameClock", string.format("대결  %02d:%02d", math.floor(Now / 60), math.floor(Now % 60)))

	-- 내 체력
	local MaxHP = C.Stats.MaxHP
	local HP = math.max(0, math.min(MaxHP, C.HP()))
	Find(S, "PlayerHealth"):SetPercent(HP / MaxHP)
	Text(S, "PlayerHealthText", C.IsDead() and "사망" or string.format("%d / %d", math.floor(HP + 0.5), MaxHP))

	-- 적 봇
	local EnemyMax = C.EnemyMaxHP()
	local EnemyHP = math.max(0, math.min(EnemyMax, C.EnemyHP()))
	Find(S, "TargetHealth"):SetPercent(EnemyHP / EnemyMax)
	Text(S, "TargetHealthText", string.format("%d / %d", math.floor(EnemyHP + 0.5), math.floor(EnemyMax)))
	Text(S, "TargetName", C.EnemyAlive() and "적 가렌 (봇)" or "적 가렌 · 부활 대기")
	Text(S, "TargetDamage", string.format("처치 %d / 사망 %d", Value("Red", "Kills", 0), Value("Red", "Deaths", 0)))

	-- 가운데 큰 글자: 부활까지 남은 시간
	Text(S, "RespawnText", C.IsDead() and string.format("부활까지 %d초", math.ceil(C.RespawnIn())) or "")

	-- 귀환(B): 슬롯에는 남은 시간, HUD 위에는 작은 글씨와 진행 막대
	local Recalling = C.IsRecalling()
	local RecallLeft = C.RecallIn()
	Find(S, "BCooldown"):SetPercent(C.IsDead() and 1 or 0)
	Find(S, "BActive"):SetPercent(Recalling and 1 or 0)
	Text(S, "BTimer", Recalling and tostring(math.ceil(RecallLeft)) or "")
	Text(S, "RecallText", Recalling and string.format("귀환 중  %.1f초", RecallLeft) or "")
	Find(S, "RecallBar"):SetPercent(Recalling and (1.0 - RecallLeft / C.Stats.RecallDuration) or 0)
end

---------------------------------------------------------------------------
-- 월드를 따라가는 표시 (매 프레임): 머리 위 롤 체력바, 미니언 체력바, 미니맵 점
-- 위젯은 화면 밖(-1000)에 만들어 두고 WorldToHUD로 구한 위치로 옮긴다. 화면 크기와 상관없이 같은 픽셀 크기다.
---------------------------------------------------------------------------
local Hidden = -1000.0
local ChampionLift = 330.0      -- 캡슐 중심에서 머리 위까지(cm). 낮으면 바가 캐릭터를 가린다
local MinionLift = 300.0        -- 미니언 발에서 위까지(cm)
local BarW, BarH = 134.0, 36.0
-- 미니맵: Minimap.png가 덮는 월드 범위 (위=+X, 오른쪽=+Y). 이미지는 패널 안 (4,4)에서 272x272
local MapX0, MapY0, MapSize, MapPixels, MapInset = -17500.0, -18500.0, 34000.0, 272.0, 4.0

local function Place(S, Name, X, Y)
	Find(S, Name):SetPosition(X, Y)
end

local function MapPoint(Location)
	local U = (Location.y - MapY0) / MapSize
	local V = 1.0 - (Location.x - MapX0) / MapSize
	U = math.max(0.0, math.min(1.0, U))
	V = math.max(0.0, math.min(1.0, V))
	return MapInset + U * MapPixels, MapInset + V * MapPixels
end

-- Prefix: "PBar"(나) / "EBar"(적). 잔상 비율은 S[Prefix .. "Trail"]에 둔다
local function UpdateChampionBar(S, Prefix, Actor, bAlive, HP, MaxHP, Level, Name, DeltaTime, Now, LastHit)
	if Actor == nil or not bAlive then
		Place(S, Prefix, Hidden, Hidden)
		S[Prefix .. "Trail"] = nil
		return
	end
	local X, Y = Ctx.WorldToHUD(Actor.Location + FVector(0, 0, ChampionLift))
	if X == nil then
		Place(S, Prefix, Hidden, Hidden)
		return
	end
	Place(S, Prefix, X - BarW * 0.5, Y - BarH)
	local Fraction = math.max(0.0, math.min(1.0, HP / MaxHP))
	local Trail = S[Prefix .. "Trail"]
	if Trail == nil or Fraction >= Trail then
		Trail = Fraction
	elseif Now - LastHit > 0.35 then
		Trail = math.max(Fraction, Trail - 0.8 * DeltaTime) -- 맞고 잠깐 뒤 천천히 줄어드는 잔상
	end
	S[Prefix .. "Trail"] = Trail
	Find(S, Prefix .. "Fill"):SetPercent(Fraction)
	Find(S, Prefix .. "Trail"):SetPercent(Trail)
	Text(S, Prefix .. "Level", tostring(Level))
	Text(S, Prefix .. "Name", Name)
end

local function Level(Team)
	return math.min(18, 1 + math.floor(Ctx.GetGameValue("GarenDemo." .. Team .. ".Kills", 0)))
end

-- Owner: 플레이어 가렌 액터, Minions: GarenDemoMinions 표
function HUD.UpdateWorld(S, C, Owner, Minions, DeltaTime)
	if S.HUDWidget == nil or not S.HUDWidget:IsValid() then return end
	local Now = C.Now()

	-- 머리 위 체력바
	UpdateChampionBar(S, "PBar", Owner, not C.IsDead(), C.HP(), C.Stats.MaxHP, Level("Blue"), "가렌",
		DeltaTime, Now, C.LastDamagedAt())
	local Enemy = C.Enemy()
	local EnemyHP = C.EnemyHP()
	if S.EnemyLastHP and EnemyHP < S.EnemyLastHP - 0.5 then
		S.EnemyHitAt = Now
	end
	S.EnemyLastHP = EnemyHP
	UpdateChampionBar(S, "EBar", Enemy, C.EnemyAlive(), EnemyHP, C.EnemyMaxHP(), Level("Red"), "적 가렌",
		DeltaTime, Now, S.EnemyHitAt or -100)

	-- 미니언 체력바와 미니맵 점 (최대 6)
	local Slot = 0
	S.MinionColors = S.MinionColors or {}
	for _, Minion in ipairs(Minions and Minions.List or {}) do
		if Slot >= 6 then break end
		if Minions.Alive(Minion) then
			local Location = Minion.Actor.Location
			local Bar = "MBar" .. Slot
			local Dot = "MapMinion" .. Slot
			if S.MinionColors[Slot] ~= Minion.Team then
				S.MinionColors[Slot] = Minion.Team
				local R, G, B = 0.29, 0.55, 0.88
				if Minion.Team ~= "Blue" then R, G, B = 0.78, 0.22, 0.18 end
				Find(S, Bar .. "Fill"):SetColor(R, G, B)
				Find(S, Dot):SetColor(R, G, B)
			end
			local X, Y = Ctx.WorldToHUD(Location + FVector(0, 0, MinionLift))
			if X then
				Place(S, Bar, X - 31, Y - 8)
			else
				Place(S, Bar, Hidden, Hidden)
			end
			Find(S, Bar .. "Fill"):SetPercent(math.max(0.0, Minion.HP / Minions.MaxHP))
			local MX, MY = MapPoint(Location)
			Place(S, Dot, MX - 3, MY - 3)
			Slot = Slot + 1
		end
	end
	for Index = Slot, 5 do
		Place(S, "MBar" .. Index, Hidden, Hidden)
		Place(S, "MapMinion" .. Index, Hidden, Hidden)
	end

	-- 미니맵 가렌 아이콘 (테두리 색으로 편 구분)
	local function MapChampion(Name, Actor, bAlive)
		if Actor == nil or not bAlive then
			Place(S, Name, Hidden, Hidden)
			Place(S, Name .. "Ring", Hidden, Hidden)
			return
		end
		local MX, MY = MapPoint(Actor.Location)
		Place(S, Name .. "Ring", MX - 10, MY - 10)
		Place(S, Name, MX - 8, MY - 8)
	end
	MapChampion("MapEnemy", Enemy, C.EnemyAlive())
	MapChampion("MapPlayer", Owner, not C.IsDead())
end

return HUD
end
