-- 가렌 데모: 플레이어 가렌 (롤 방식 조작)
--   우클릭(땅)     : 이동. 맵에 NavMesh가 구워져 있으면 길찾기, 없으면 직선 이동
--   우클릭(허수아비): 사거리까지 다가가서 평타 반복
--   Q              : 결정타. 이동 속도 증가 + 다음 평타 강화 (추가 피해)
--   E              : 심판. 3초 동안 회전하며 주변에 지속 피해 (회전 중 이동 가능)
--   R              : 데마시아의 정의. 사거리 안 허수아비에게 하늘에서 검이 떨어진다 (잃은 체력 비례 피해)
--   H              : 정지 (W/A/S/D는 엔진 기본 이동 입력이라 스킬에 쓰지 않는다)
--   T              : 춤 (이동하면 끊긴다)
-- 허수아비와는 GameValue로 통신한다: 피해는 GarenDemo.PendingDamage에 더하고,
-- 허수아비 체력/생존 여부는 GarenDemo.DummyHP / GarenDemo.DummyAlive에서 읽는다.

-- 이펙트 모듈. 스폰/코루틴 함수는 이 스크립트 환경에서 감싸서 넘긴다 (주인 액터를 찾기 위해)
local FX = Require("Content/Scripts/GarenDemoFX.lua")({
	SpawnMesh = function(...) return SpawnMesh(...) end,
	SpawnText = function(...) return SpawnText(...) end,
	StartCoroutine = function(Fn) return StartCoroutine(Fn) end,
})
local K = FX.Scale -- 거리와 속도 배율 (롤 수치 x K = 이 맵의 cm)

local DummyName = "GarenDummy"
local AnimRoot = "Content/FBX/Garen/Garen_Garen_"
local TraceDistance = 200000.0
-- 우클릭 목표를 내비메시에 붙이는 범위(cm). 벽이나 장애물 위를 찍어도 이 범위 안의 가장 가까운 곳까지 간다.
-- 수직은 작게 두어 다른 층 바닥에 붙지 않게 한다.
local ClickGoalExtentH = 1000.0
local ClickGoalExtentV = 200.0

local MoveSpeed = 340.0 * K      -- 롤 가렌 기본 이속 340
local AttackRange = 200.0 * K    -- 캡슐 중심 간 거리 기준
local AttackInterval = 1.0       -- 평타 주기(초)
local AttackHitDelay = 0.35      -- 평타 시작 후 피해가 들어가는 시점
local AttackDamage = 66
local CritChance = 0.25
local QBonusDamage = 30
local QWindow = 4.5
local QSpeedBonus = 0.35         -- 결정타 이속 +35%
local QSpeedDuration = 2.5
local ECooldown, QCooldown, RCooldown = 6.0, 4.0, 10.0
local EDuration, ETickInterval, ERadius, ETickDamage = 3.0, 0.3, 325.0 * K, 14
local RRange, RBaseDamage, RMissingRatio = 400.0 * K, 150, 0.35
local RHitDelay = 0.55
local ChestHeight = 130.0 * K    -- 발바닥 기준 가슴 높이
local HeadHeight = 270.0 * K

local S = script_state
local atan2 = math.atan

local function Anim(Name)
	return AnimRoot .. Name .. "_anm.anim.bin"
end

local function Dummy()
	local Actor = GetActorByName(DummyName)
	if Actor and Actor:IsValid() then
		return Actor
	end
	return nil
end

local function DummyAlive()
	return GetGameValue("GarenDemo.DummyAlive", 1) > 0.5
end

local function Flat(V)
	return FVector(V.x, V.y, 0.0)
end

local function FlatDistance(A, B)
	return Flat(A - B):Length()
end

-- 캡슐 중심이 아니라 발바닥 위치 (이펙트 기준점)
local function Feet(Actor)
	return Actor.Location - FVector(0, 0, S.HalfHeight or (125.0 * K))
end

local function YawTo(From, To)
	local D = Flat(To - From)
	return math.deg(atan2(D.y, D.x))
end

local function FaceTowards(Target)
	if FlatDistance(Target, obj.Location) < 1.0 then
		return
	end
	obj.Rotation = FRotator(0.0, YawTo(obj.Location, Target), 0.0)
end

local function DealDamage(Amount, bCrit)
	SetGameValue("GarenDemo.PendingDamage", GetGameValue("GarenDemo.PendingDamage", 0) + Amount)
	SetGameValue("GarenDemo.PendingCrit", (bCrit and 1) or GetGameValue("GarenDemo.PendingCrit", 0))
end

local function Notice(Text)
	FX.FloatText(Text, Feet(obj) + FVector(0, 0, HeadHeight + 40 * K), 50 * K, 50 * K, 0.9)
end

---------------------------------------------------------------------------
-- 애니메이션 그래프
---------------------------------------------------------------------------
local function BuildAnimGraph()
	local G = obj:CreateAnimGraph()
	local function Player(Name, Options)
		local Seq = G:LoadSequence(Anim(Name))
		if not Seq then
			error("[GarenDemo] animation not found: " .. Anim(Name))
		end
		return G:SequencePlayer(Seq, Options)
	end

	local SM = G:StateMachine()
	local Idle = SM:AddState("Idle", Player("garen_2013_idle1", { Loop = true }))
	local Run = SM:AddState("Run", Player("garen_2013_run", { Loop = true }))
	local RunQ = SM:AddState("RunQ", Player("garen_2013_run_spell1", { Loop = true }))
	local Atk1 = SM:AddState("Attack1", Player("garen_2013_attack_01", { PlayRate = 2.0 }), { OnEnter = { Bool = "DoAttack1", Value = false } })
	local Atk2 = SM:AddState("Attack2", Player("garen_2013_attack_02", { PlayRate = 2.0 }), { OnEnter = { Bool = "DoAttack2", Value = false } })
	local Crit = SM:AddState("Crit", Player("garen_2013_crit", { PlayRate = 2.0 }), { OnEnter = { Bool = "DoCrit", Value = false } })
	local Q = SM:AddState("Q", Player("garen_2013_spell1", { PlayRate = 1.0 }), { OnEnter = { Bool = "DoQ", Value = false } })
	local E = SM:AddState("E", Player("garen_base_spell3_0", { Loop = true, PlayRate = 1.3 }))
	local R = SM:AddState("R", Player("garen_2013_spell4", { PlayRate = 1.0 }), { OnEnter = { Bool = "DoR", Value = false } })
	local Dance = SM:AddState("Dance", Player("garen_2013_dance_loop", { Loop = true }))

	local Moving = { Float = "Speed", Op = ">", Value = 30 }
	local Stopped = { Float = "Speed", Op = "<=", Value = 30 }
	local Fast = { Crossfade = 0.1 }

	SM:AddTransition(Idle, Run, Moving, Fast)
	SM:AddTransition(Run, Idle, Stopped, { Crossfade = 0.15 })
	-- 결정타 이속 증가 중에는 전용 질주 모션
	SM:AddTransition(Run, RunQ, { Bool = "QBuff" }, Fast)
	SM:AddTransition(RunQ, Run, { Bool = "QBuff", Value = false }, Fast)
	SM:AddTransition(RunQ, Idle, Stopped, { Crossfade = 0.15 })

	-- 평타/스킬은 Idle, Run, Dance 밖에서 들어간다. Bool은 상태에 들어가며 끈다(OnEnter).
	for _, From in ipairs({ Idle, Run, RunQ, Dance }) do
		SM:AddTransition(From, Atk1, { Bool = "DoAttack1" }, { Crossfade = 0.08, Priority = 3 })
		SM:AddTransition(From, Atk2, { Bool = "DoAttack2" }, { Crossfade = 0.08, Priority = 3 })
		SM:AddTransition(From, Crit, { Bool = "DoCrit" }, { Crossfade = 0.08, Priority = 3 })
		SM:AddTransition(From, Q, { Bool = "DoQ" }, { Crossfade = 0.08, Priority = 4 })
		SM:AddTransition(From, R, { Bool = "DoR" }, { Crossfade = 0.08, Priority = 5 })
		SM:AddTransition(From, E, { Bool = "Spinning" }, { Crossfade = 0.1, Priority = 6 })
	end
	SM:AddTransition(Idle, Dance, { Bool = "Dancing" }, { Crossfade = 0.2 })
	SM:AddTransition(Dance, Idle, { Bool = "Dancing", Value = false }, { Crossfade = 0.2 })
	SM:AddTransition(Dance, Run, Moving, Fast)

	for _, From in ipairs({ Atk1, Atk2, Crit, Q }) do
		SM:AddTransition(From, E, { Bool = "Spinning" }, { Crossfade = 0.1, Priority = 6 })
		SM:AddTransition(From, R, { Bool = "DoR" }, { Crossfade = 0.08, Priority = 5 })
		SM:AddTransition(From, Run, Moving, { Crossfade = 0.15, Priority = 1 })
		SM:AddTransition(From, Idle, { Finished = true }, { Crossfade = 0.15 })
	end
	SM:AddTransition(E, Idle, { Bool = "Spinning", Value = false }, { Crossfade = 0.15 })
	SM:AddTransition(R, Idle, { Finished = true }, { Crossfade = 0.2 })

	SM:SetInitialState(Idle)
	G:SetRoot(SM)
	S.Graph = G
end

---------------------------------------------------------------------------
-- 입력
---------------------------------------------------------------------------
local function EnableClickInput()
	local CaptureMode = GetMouseCaptureMode()
	if CaptureMode == nil then
		return false
	end
	local WorldClickWasEnabled = IsWorldClickEnabled()
	if not SetWorldClickEnabled(true) then
		return false
	end
	if not SetMouseCaptureMode("NoCapture") then
		SetWorldClickEnabled(WorldClickWasEnabled)
		return false
	end
	S.PreviousCaptureMode = CaptureMode
	S.PreviousWorldClick = WorldClickWasEnabled
	SetIgnoreLookInput(true)
	return true
end

-- 경로 이동. NavMesh가 없으면 직선 이동으로 바꾼다.
local function MoveTo(Goal, Radius, ExtentH, ExtentV)
	S.ManualGoal = nil
	if S.UseNav ~= false then
		local Result = MoveToLocation(Goal, Radius or 12.0, ExtentH, ExtentV)
		if Result == "Success" or Result == "PartialPath" then
			S.UseNav = true
			return
		end
		if Result == "NoNavigationData" then
			if S.UseNav == nil then
				print("[GarenDemo] NavMesh가 없어 직선 이동을 씁니다. Build > Build Navigation으로 구우면 길찾기를 씁니다.")
			end
			S.UseNav = false
		else
			print("[GarenDemo] MoveToLocation: " .. tostring(Result))
			return
		end
	end
	S.ManualGoal = Goal
	S.ManualRadius = Radius or 12.0
end

local function StopMove()
	S.ManualGoal = nil
	if S.UseNav then
		MoveToLocation(obj.Location, 50.0)
	end
end

local function HandleRightClick()
	local X, Y = ConsumeCursorClick()
	if X == nil or Y == nil then
		return
	end
	local Origin, Direction = ScreenToWorldRay(X, Y)
	if Origin == nil or Direction == nil then
		return
	end
	local Hit = LineTrace(Origin, Origin + Direction * TraceDistance, "Visibility", obj)
	if Hit == nil then
		return
	end

	S.Graph:SetBool("Dancing", false)
	local Target = Dummy()
	local bOnDummy = Target ~= nil and ((Hit.Actor ~= nil and Hit.Actor == Target) or FlatDistance(Hit.ImpactPoint, Target.Location) < 130.0 * K)
	if bOnDummy and DummyAlive() then
		S.AttackTarget = true
		S.NextChaseUpdate = 0.0
		FX.GroundRing(Feet(Target), FX.Red, 260 * K, 150 * K, 0.35, 1.0)
		return
	end

	if Hit.ImpactNormal.z <= 0.0 then
		return
	end
	S.AttackTarget = false
	-- 롤의 초록색 이동 표시
	FX.GroundRing(Hit.ImpactPoint, FX.Green, 150 * K, 40 * K, 0.35, 1.0)
	MoveTo(Hit.ImpactPoint, nil, ClickGoalExtentH, ClickGoalExtentV)
end

---------------------------------------------------------------------------
-- 전투
---------------------------------------------------------------------------
local function ScheduleHit(Delay, Fn)
	StartCoroutine(function()
		wait(Delay)
		Fn()
	end)
end

local function BasicAttack(Now, Target)
	S.NextAttackTime = Now + AttackInterval
	FaceTowards(Target.Location)

	local bQ = S.QReadyUntil ~= nil and Now <= S.QReadyUntil
	local bCrit = not bQ and math.random() < CritChance
	local Damage = AttackDamage
	if bQ then
		S.QReadyUntil = nil
		Damage = Damage + QBonusDamage
		S.Graph:SetBool("DoQ", true)
	elseif bCrit then
		Damage = math.floor(Damage * 1.75)
		S.Graph:SetBool("DoCrit", true)
	else
		S.AttackFlip = not S.AttackFlip
		S.Graph:SetBool(S.AttackFlip and "DoAttack1" or "DoAttack2", true)
	end

	local Flip = S.AttackFlip
	ScheduleHit(AttackHitDelay, function()
		if not DummyAlive() then
			return
		end
		DealDamage(Damage, bCrit or bQ)
		local Victim = Dummy()
		if Victim == nil then
			return
		end
		local Yaw = YawTo(obj.Location, Victim.Location)
		local SlashAt = Feet(obj) + FVector(0, 0, ChestHeight * 0.8)
		local HitAt = Feet(Victim) + FVector(0, 0, ChestHeight)
		if bQ then
			-- 결정타: 머리 위로 내려찍는 금빛 충격
			FX.Slash(SlashAt, Yaw, 420 * K, FX.Gold, 0.25, Flip)
			FX.GroundGlow(Feet(Victim), FX.Gold, 420 * K, 0.6, 1.0)
			FX.GroundRing(Feet(Victim), FX.Gold, 80 * K, 380 * K, 0.4, 1.0)
			FX.Flash(HitAt, FX.Gold, 220 * K, 0.3)
			FX.FloatText("침묵!", HitAt + FVector(0, 0, 120 * K), 50 * K, 40 * K, 0.8)
			StartCameraShake(0.6)
			StartHitStop(0.07, 0.05)
		elseif bCrit then
			FX.Slash(SlashAt, Yaw, 380 * K, FX.Red, 0.22, Flip)
			FX.Flash(HitAt, { 1.0, 0.55, 0.2 }, 200 * K, 0.25)
			StartCameraShake(0.35)
			StartHitStop(0.05, 0.1)
		else
			FX.Slash(SlashAt, Yaw, 300 * K, FX.White, 0.18, Flip)
			FX.Flash(HitAt, FX.White, 120 * K, 0.18)
		end
	end)
end

local function UpdateAttack(Now)
	if not S.AttackTarget then
		return
	end
	local Target = Dummy()
	if Target == nil or not DummyAlive() then
		S.AttackTarget = false
		return
	end

	local Distance = FlatDistance(Target.Location, obj.Location)
	if Distance > AttackRange then
		-- 대상이 사거리 밖이면 0.25초마다 경로를 다시 잡는다
		if Now >= (S.NextChaseUpdate or 0.0) then
			S.NextChaseUpdate = Now + 0.25
			MoveTo(Target.Location, AttackRange * 0.8)
		end
		return
	end

	if S.ManualGoal ~= nil or S.UseNav then
		StopMove()
	end
	if S.Spinning then
		return -- 회전 중에는 평타를 쓰지 않는다 (롤과 같음)
	end
	if Now >= (S.NextAttackTime or 0.0) then
		BasicAttack(Now, Target)
	end
end

-- 결정타 이동 속도 증가 (+ 발밑 금빛 잔상)
local function UpdateQBuff(Now)
	local bActive = S.QSpeedUntil ~= nil and Now < S.QSpeedUntil
	if bActive ~= S.QBuffApplied then
		S.QBuffApplied = bActive
		local Speed = MoveSpeed * (bActive and (1.0 + QSpeedBonus) or 1.0)
		obj.MaxWalkSpeed = Speed
		S.CurrentMoveSpeed = Speed
		S.Graph:SetBool("QBuff", bActive)
		if not bActive then
			S.QSpeedUntil = nil
		end
	end
	-- 버프 동안 발밑을 따라다니는 금빛 오라
	if bActive then
		local At = Feet(obj) + FVector(0, 0, FX.GroundLift + 2)
		if S.QAura == nil or not S.QAura:IsValid() then
			S.QAura = FX.Spawn("Plane", At, nil, 260 * K / 100.0, FX.Gold, 0.8, FX.Tex.Ring)
		end
		local Pulse = 0.8 + 0.2 * math.sin(Now * 14.0)
		local Remain = math.min(1.0, (S.QSpeedUntil - Now) / 0.3)
		local Size = 260 * K * Pulse / 100.0
		S.QAura.Location = At
		S.QAura.Scale = FVector(Size, Size, Size)
		S.QAura:SetEffectColor(FX.Gold[1], FX.Gold[2], FX.Gold[3], 0.8 * Remain)
	elseif S.QAura ~= nil then
		if S.QAura:IsValid() then
			S.QAura:Destroy()
		end
		S.QAura = nil
	end
	-- 달리는 동안 뒤에 남는 금빛 잔상
	if bActive and (S.Speed or 0.0) > 30.0 and Now >= (S.NextQTrail or 0.0) then
		S.NextQTrail = Now + 0.05
		FX.GroundGlow(Feet(obj), FX.Gold, 200 * K, 0.45, 1.0)
		FX.Flash(Feet(obj) + FVector(0, 0, ChestHeight * 0.6), FX.Gold, 60 * K, 0.2)
	end
end

local function CastQ(Now)
	if Now < (S.QReadyAt or 0.0) then
		Notice(string.format("Q %.1f", S.QReadyAt - Now))
		return
	end
	S.QReadyAt = Now + QCooldown
	S.QReadyUntil = Now + QWindow
	S.QSpeedUntil = Now + QSpeedDuration
	S.NextAttackTime = math.min(S.NextAttackTime or 0.0, Now) -- 결정타는 평타 타이머를 초기화한다
	local At = Feet(obj)
	FX.GroundRing(At, FX.Gold, 80 * K, 300 * K, 0.35, 1.0)
	FX.GroundGlow(At, FX.Gold, 260 * K, 0.45, 0.9)
	FX.Flash(At + FVector(0, 0, ChestHeight), FX.Gold, 160 * K, 0.25)
	Notice("결정타!")
end

local function CastE(Now)
	if S.Spinning then
		return
	end
	if Now < (S.EReadyAt or 0.0) then
		Notice(string.format("E %.1f", S.EReadyAt - Now))
		return
	end
	S.EReadyAt = Now + ECooldown
	S.Spinning = true
	S.SpinEnd = Now + EDuration
	S.NextSpinTick = Now
	S.SpinYaw = 0.0
	S.Graph:SetBool("Spinning", true)

	-- 회전 이펙트: 발밑 범위 링 + 몸 둘레를 도는 칼날 궤적 두 장. UpdateE가 따라다니게 한다
	local At = Feet(obj)
	S.SpinRing = FX.Spawn("Plane", At + FVector(0, 0, FX.GroundLift), nil, ERadius * 2 / 100.0, FX.Gold, 0.35, FX.Tex.Ring)
	S.SpinBlades = {
		FX.Spawn("Plane", At + FVector(0, 0, ChestHeight * 0.7), nil, ERadius * 1.7 / 100.0, FX.Gold, 0.9, FX.Tex.Slash),
		FX.Spawn("Plane", At + FVector(0, 0, ChestHeight * 0.55), nil, ERadius * 1.5 / 100.0, FX.White, 0.7, FX.Tex.Slash),
	}
end

local function DestroySpinFX()
	if S.SpinRing and S.SpinRing:IsValid() then
		S.SpinRing:Destroy()
	end
	for _, Blade in ipairs(S.SpinBlades or {}) do
		if Blade:IsValid() then
			Blade:Destroy()
		end
	end
	S.SpinRing = nil
	S.SpinBlades = nil
end

local function UpdateE(Now, DeltaTime)
	if not S.Spinning then
		return
	end
	if Now >= S.SpinEnd then
		S.Spinning = false
		S.Graph:SetBool("Spinning", false)
		DestroySpinFX()
		return
	end

	local At = Feet(obj)
	S.SpinYaw = (S.SpinYaw + 900.0 * DeltaTime) % 360.0
	local Remain = S.SpinEnd - Now
	local Alpha = math.min(1.0, Remain / 0.3) -- 끝날 때 살짝 페이드
	if S.SpinRing and S.SpinRing:IsValid() then
		S.SpinRing.Location = At + FVector(0, 0, FX.GroundLift)
		S.SpinRing:SetEffectColor(FX.Gold[1], FX.Gold[2], FX.Gold[3], 0.35 * Alpha)
	end
	for I, Blade in ipairs(S.SpinBlades or {}) do
		if Blade:IsValid() then
			Blade.Location = At + FVector(0, 0, ChestHeight * (I == 1 and 0.7 or 0.55))
			Blade.Rotation = FRotator(0, S.SpinYaw + (I - 1) * 180.0, 0)
			local C = I == 1 and FX.Gold or FX.White
			Blade:SetEffectColor(C[1], C[2], C[3], (I == 1 and 0.9 or 0.7) * Alpha)
		end
	end

	if Now >= S.NextSpinTick then
		S.NextSpinTick = S.NextSpinTick + ETickInterval
		local Target = Dummy()
		if Target and DummyAlive() and FlatDistance(Target.Location, obj.Location) <= ERadius then
			DealDamage(ETickDamage, false)
			FX.Flash(Feet(Target) + FVector(0, 0, ChestHeight), FX.Gold, 110 * K, 0.15)
		end
	end
end

local function CastR(Now)
	if Now < (S.RReadyAt or 0.0) then
		Notice(string.format("R %.1f", S.RReadyAt - Now))
		return
	end
	local Target = Dummy()
	if Target == nil or not DummyAlive() or FlatDistance(Target.Location, obj.Location) > RRange then
		Notice("사거리 밖")
		-- 사거리를 바닥에 잠깐 보여 준다
		FX.GroundRing(Feet(obj), FX.Gold, RRange * 2, RRange * 2, 0.5, 0.6)
		return
	end
	S.RReadyAt = Now + RCooldown
	StopMove()
	FaceTowards(Target.Location)
	S.Graph:SetBool("Dancing", false)
	S.Graph:SetBool("DoR", true)
	S.NextAttackTime = Now + 1.2
	FX.JusticeSword(Feet(Target), RHitDelay, function()
		if DummyAlive() then
			local MaxHP = GetGameValue("GarenDemo.DummyMaxHP", 1000)
			local HP = GetGameValue("GarenDemo.DummyHP", MaxHP)
			DealDamage(math.floor(RBaseDamage + (MaxHP - HP) * RMissingRatio), true)
		end
		FX.FloatText("데마시아!", Feet(obj) + FVector(0, 0, HeadHeight + 60 * K), 70 * K, 70 * K, 1.0)
		StartCameraShake(1.0)
		StartHitStop(0.1, 0.05)
	end)
end

---------------------------------------------------------------------------
-- 이동 (직선 이동 모드)과 애니메이션 속도
---------------------------------------------------------------------------
local function UpdateManualMove(DeltaTime)
	if S.ManualGoal == nil then
		return
	end
	local Location = obj.Location
	local ToGoal = Flat(S.ManualGoal - Location)
	local Distance = ToGoal:Length()
	if Distance <= S.ManualRadius then
		S.ManualGoal = nil
		return
	end
	local Step = math.min((S.CurrentMoveSpeed or MoveSpeed) * DeltaTime, Distance)
	local Direction = ToGoal / Distance
	obj.Location = Location + Direction * Step
	obj.Rotation = FRotator(0.0, math.deg(atan2(Direction.y, Direction.x)), 0.0)
end

local function UpdateSpeed(DeltaTime)
	local Location = obj.Location
	local Speed = 0.0
	if S.LastLocation ~= nil and DeltaTime > 0.0 then
		Speed = FlatDistance(Location, S.LastLocation) / DeltaTime
	end
	S.LastLocation = Location
	-- 프레임마다 튀는 값을 부드럽게
	S.Speed = (S.Speed or 0.0) * 0.6 + Speed * 0.4
	S.Graph:SetFloat("Speed", S.Speed)
	if S.Speed > 30.0 then
		S.Graph:SetBool("Dancing", false)
	end
end

---------------------------------------------------------------------------
-- 엔진 콜백
---------------------------------------------------------------------------
function BeginPlay()
	BuildAnimGraph()
	S.HalfHeight = obj.Location.z - (GetGameValue("GarenDemo.GroundZ", -8.0))
	obj.MaxWalkSpeed = MoveSpeed
	S.CurrentMoveSpeed = MoveSpeed
	S.QBuffApplied = false
	if not IsPlayerControlled() then
		print("[GarenDemo] GarenPlayer가 빙의되지 않았습니다. 씬에서 첫 번째 Pawn이어야 합니다.")
		return
	end
	EnableClickInput()
	print("[GarenDemo] 우클릭 이동/공격, Q/E/R 스킬, H 정지, T 춤")
end

function OnReload()
	-- 핫 리로드 때 엔진이 수동 그래프를 비우므로 다시 만든다
	BuildAnimGraph()
	S.QBuffApplied = nil
end

function Tick(DeltaTime)
	if S.Graph == nil or not IsPlayerControlled() then
		return
	end
	if S.PreviousCaptureMode == nil and not EnableClickInput() then
		return
	end

	-- 쿨타임과 공격 주기는 Tick의 dt를 쌓은 게임 시간으로 잰다 (일시정지/TimeDilation과 맞도록)
	S.Clock = (S.Clock or 0.0) + DeltaTime
	local Now = S.Clock
	HandleRightClick()

	if IsKeyPressed("Q") then CastQ(Now) end
	if IsKeyPressed("E") then CastE(Now) end
	if IsKeyPressed("R") then CastR(Now) end
	if IsKeyPressed("H") then
		S.AttackTarget = false
		StopMove()
	end
	if IsKeyPressed("T") then
		S.AttackTarget = false
		StopMove()
		S.Graph:SetBool("Dancing", true)
	end

	UpdateAttack(Now)
	UpdateE(Now, DeltaTime)
	UpdateManualMove(DeltaTime)
	UpdateSpeed(DeltaTime)
	UpdateQBuff(Now)
end

function EndPlay()
	DestroySpinFX()
	if S.QAura and S.QAura:IsValid() then
		S.QAura:Destroy()
	end
	S.QAura = nil
	if S.PreviousCaptureMode == nil then
		return
	end
	SetIgnoreLookInput(false)
	SetWorldClickEnabled(S.PreviousWorldClick)
	SetMouseCaptureMode(S.PreviousCaptureMode)
	S.PreviousCaptureMode = nil
	S.PreviousWorldClick = nil
end
