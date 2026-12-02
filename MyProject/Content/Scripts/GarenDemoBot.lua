-- 가렌 데모: 적 봇 가렌. 전투 로직은 GarenDemoChampion.lua를 플레이어와 같이 쓰고, 여기서는 판단(AI)만 한다.
-- 맵 우상단 진영에서 출발해 플레이어를 찾아가 싸운다.
--   추격/평타 : 플레이어가 살아 있으면 다가가 평타
--   Q          : 거리를 좁힐 때, 또는 사거리 안에서 평타 강화용
--   W          : 맞고 있는데 체력이 줄었거나, 상대가 심판(E)으로 붙었을 때
--   E          : 상대가 회전 범위 안에 있을 때 (결정타 강화 평타를 먼저 쓴다)
--   R          : 처형 가능할 때 (R 피해 >= 상대 체력), 또는 상대 체력이 낮을 때
--   D(점화)    : 상대 체력이 40% 아래거나, 점화 + R로 잡을 수 있을 때
--   F(점멸)    : 처형 거리가 조금 모자랄 때 붙거나, 빈사 상태에서 도망칠 때
--   후퇴       : 체력이 25% 아래고 상대보다 불리하면 진영으로 돌아가 회복한다
-- 판단은 0.15~0.3초마다 해서 사람처럼 약간 늦게 반응한다.

local Engine = setmetatable({}, { __index = function(T, Name)
	local Fn = function(...) return _ENV[Name](...) end
	rawset(T, Name, Fn)
	return Fn
end })

local S = script_state
local C = Require("Content/Scripts/GarenDemoChampion.lua")(Engine, obj, S, {
	Team = "Red",
	Enemy = "GarenPlayer",
	Title = "적 가렌",
	Controlled = false,
})
local Stats = C.Stats
local Turrets = Require("Content/Scripts/GarenDemoTurrets.lua")
local Minions = Require("Content/Scripts/GarenDemoMinions.lua")

local RetreatHP = 0.25     -- 이 비율 아래면 후퇴를 고려한다
local RecoverHP = 0.9      -- 진영에서 이만큼 찰 때까지 쉰다
local IgniteHP = 0.4
local FarmRange = 900.0 * 1.8      -- 이 안의 적 미니언은 잡으러 간다
local ChampionPriority = 600.0 * 1.8 -- 플레이어가 이보다 가까우면 미니언보다 플레이어를 노린다

local function FlatDirection(From, To)
	local D = FVector(To.x - From.x, To.y - From.y, 0.0)
	local Length = D:Length()
	if Length < 1.0 then
		return nil
	end
	return D / Length
end

local RecallSafeDistance = Stats.IgniteRange * 2.0 -- 상대가 이보다 멀면 걸어가지 않고 귀환한다

local function Retreat()
	C.StopAttack()
	S.Mode = "Retreat"
	-- 귀환 중이면 끊지 않는다 (상대가 다가오면 Think가 끊는다)
	if C.IsRecalling() then
		return
	end
	if C.DistanceToEnemy() > RecallSafeDistance or not C.EnemyAlive() then
		if C.Recall() then
			return
		end
	end
	local Home = C.HomeLocation()
	if Home and (S.RetreatRepathAt or 0) <= C.Now() then
		S.RetreatRepathAt = C.Now() + 1.0
		C.MoveToPoint(C.Feet() - obj.Location + Home, 100.0)
	end
end

local function Think()
	local Now = C.Now()
	local Enemy = C.Enemy()
	local bEnemyAlive = Enemy ~= nil and C.VisibleEnemy()
	local HPFrac = C.HP() / Stats.MaxHP
	local EnemyHP = C.EnemyHP()
	local EnemyFrac = EnemyHP / C.EnemyMaxHP()
	local Distance = bEnemyAlive and C.DistanceToEnemy() or math.huge

	-- 포탑에 찍혔으면 추격/공격보다 사거리 이탈을 우선한다.
	local Threat = Turrets.TargetingChampion("Red")
	if Threat then
		C.StopAttack()
		if C.Ready("W") then C.CastW() end
		local Away = FlatDirection(Threat.Location, obj.Location)
		if Away then C.MoveToPoint(Threat.Location + Away * (Turrets.Range + 500), 100) end
		S.Mode = "EvadeTurret"
		return
	end

	-- 귀환 중: 상대가 가까이 오면 끊고 도망치거나 싸운다. 아니면 끝날 때까지 기다린다
	if C.IsRecalling() then
		if Distance > Stats.IgniteRange * 1.2 then
			return
		end
		C.CancelRecall()
		S.Mode = nil
	end

	-- 진영에서 회복 중이면 충분히 찰 때까지 기다린다 (적이 쳐들어오면 맞서 싸운다)
	if S.Mode == "Recover" then
		if HPFrac >= RecoverHP or (bEnemyAlive and Distance < Stats.AttackRange * 2.0) then
			S.Mode = nil
		else
			return
		end
	end

	-- 멀리 있는 플레이어를 맵 끝까지 쫓기보다 미니언을 정리하고 구조물을 민다.
	if Distance > ChampionPriority * 2 and HPFrac >= 0.7 then
		local Minion = C.NearestMinion(FarmRange)
		if Minion then C.AttackMinion(Minion); return end
		local Objective = Turrets.Nearest("Red", obj.Location)
		if Objective then
			local Escort = Minions.Nearest("Blue", Objective.Location, Turrets.Range)
			if Objective.Kind == "Nexus" or Escort then
				C.AttackTurret(Objective)
			else
				C.StopAttack()
				local Away = FlatDirection(Objective.Location, obj.Location)
				if Away then C.MoveToPoint(Objective.Location + Away * (Turrets.Range + 300), 100) end
			end
			return
		end
	end

	if not bEnemyAlive then
		-- 상대가 없으면 체력이 낮을 때 진영으로 돌아가 회복하고, 괜찮으면 근처 미니언을 잡는다
		if HPFrac >= 0.7 then
			local Minion = C.NearestMinion(FarmRange)
			if Minion then
				C.AttackMinion(Minion)
				return
			end
		end
		C.StopAttack()
		if HPFrac < 0.7 and not C.InFountain() then
			Retreat()
		elseif C.InFountain() and HPFrac < RecoverHP then
			C.Stop()
			S.Mode = "Recover"
		end
		return
	end

	local bCanExecute = C.Ready("R") and C.RDamage() >= EnemyHP

	-- 불리하면 후퇴 (처형할 수 있으면 끝까지 싸운다)
	if HPFrac < RetreatHP and EnemyFrac > HPFrac + 0.1 and not bCanExecute then
		if C.InFountain() then
			C.Stop()
			S.Mode = "Recover"
			return
		end
		if S.Mode ~= "Retreat" then
			S.RetreatRepathAt = 0
		end
		Retreat()
		-- 도망치면서 보호막/이속, 바짝 붙었으면 진영 쪽으로 점멸
		if Distance < Stats.AttackRange * 1.5 then
			if C.Ready("W") then C.CastW() end
			if C.Ready("F") then
				local Direction = FlatDirection(obj.Location, C.HomeLocation())
				if Direction then C.CastFlash(Direction) end
			end
		end
		if C.Ready("Q") and Distance < Stats.IgniteRange then C.CastQ() end
		return
	end
	if S.Mode == "Retreat" and C.InFountain() then
		S.Mode = "Recover"
		C.Stop()
		return
	end
	if S.Mode == "Retreat" and HPFrac < RetreatHP + 0.1 then
		Retreat() -- 조금 회복할 때까지는 계속 후퇴
		return
	end
	S.Mode = "Fight"

	-- 처형: R 사거리 안이면 바로, 점멸 한 번이면 닿으면 점멸 후 R
	if bCanExecute then
		if Distance <= Stats.RRange then
			C.CastR()
			return
		end
		if C.Ready("F") and Distance <= Stats.RRange + Stats.FlashRange * 0.9 then
			local Direction = FlatDirection(obj.Location, Enemy.Location)
			if Direction and C.CastFlash(Direction, Distance - Stats.RRange * 0.6) then
				C.CastR()
				return
			end
		end
	end

	-- 점화: 체력이 낮거나, 점화 피해를 더하면 R로 잡을 수 있을 때
	if C.Ready("D") and Distance <= Stats.IgniteRange and (EnemyFrac < IgniteHP or (C.Ready("R") and C.RDamage() + 120 >= EnemyHP)) then
		C.CastIgnite()
	end

	-- 용기: 맞고 있으면서 체력이 줄었거나, 상대가 회전하며 붙어 있을 때
	local bUnderFire = Now - C.LastDamagedAt() < 0.6
	if C.Ready("W") and ((bUnderFire and HPFrac < 0.75) or (C.EnemySpinning() and Distance < Stats.ERadius)) then
		C.CastW()
	end

	-- 결정타: 멀면 이속으로 거리를 좁히고, 가까우면 강화 평타
	if C.Ready("Q") and not C.IsSpinning() and Distance < Stats.IgniteRange * 1.2 then
		C.CastQ()
	end

	-- 심판: 강화 평타를 쓴 뒤 범위 안이면 회전
	if C.Ready("E") and not C.QEmpowered() and Distance < Stats.ERadius * 0.85 then
		C.CastE()
	end

	-- R: 처형은 못 해도 상대 체력이 낮으면 마무리용으로
	if C.Ready("R") and Distance <= Stats.RRange and EnemyFrac < 0.3 then
		C.CastR()
	end

	-- 플레이어가 멀고 근처에 적 미니언이 있으면 미니언부터 잡는다 (이미 미니언을 치고 있으면 그대로)
	if Distance > ChampionPriority then
		if C.TargetIsMinion() then
			return
		end
		local Minion = C.NearestMinion(FarmRange)
		if Minion then
			C.AttackMinion(Minion)
			return
		end
	end
	C.AttackEnemy()
end

-- 플레이어를 잡으면 잠깐 뒤 도발하고(가끔은 웃는다), 그동안은 판단을 쉰다
local function UpdateEmotes()
	local Now = C.Now()
	local bEnemyAlive = C.EnemyAlive()
	if S.EnemyWasAlive and not bEnemyAlive then
		S.EmoteAt = Now + 0.8
		S.EmoteName = math.random() < 0.7 and "Taunt" or "Laugh"
	end
	S.EnemyWasAlive = bEnemyAlive
	if S.EmoteAt and Now >= S.EmoteAt then
		S.EmoteAt = nil
		if not bEnemyAlive and C.Emote(S.EmoteName) then
			S.NextThink = Now + 2.5
		end
	end
end

---------------------------------------------------------------------------
-- 엔진 콜백
---------------------------------------------------------------------------
function BeginPlay()
	C.Begin()
	C.Learn("E")
	S.NextThink = 1.0 -- 시작하고 잠깐 숨을 고른다
end

function OnReload()
	C.Reload()
end

function Tick(DeltaTime)
	if S.Graph == nil then
		return
	end
	C.Tick(DeltaTime)
	if Turrets.Winner then return end
	-- 플레이어와 같은 포인트/랭크 제한과 상점 규칙을 사용한다.
	for _=1,18 do
		local Learned=false
		for _,Key in ipairs({"R","E","Q","W"}) do
			if C.CanLearn(Key) then C.Learn(Key); Learned=true; break end
		end
		if not Learned then break end
	end
	if C.InFountain() and not C.IsDead() then
		local HasBoots=false
		for _,Id in ipairs(C.Inventory()) do if Id=="Boots" then HasBoots=true end end
		if not HasBoots and C.Gold()>=300 then C.Buy(3)
		elseif #C.Inventory()<5 and C.Gold()>=400 then C.Buy(C.HP()/Stats.MaxHP<0.6 and 2 or 1) end
	end
	if C.IsDead() then
		S.Mode = nil
		S.EmoteAt = nil
		return
	end
	UpdateEmotes()
	if C.Now() >= (S.NextThink or 0) then
		S.NextThink = C.Now() + 0.15 + math.random() * 0.15
		Think()
	end
end

function EndPlay()
	C.End()
end
