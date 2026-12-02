-- 저장소 루트에서 lua Setup/Tests/GarenDemoGameplay.lua
-- 실제 게임 모듈 + 엔진 API 대역. 에디터에서 좌표/외형/길찾기 확인은 별도로 필요하다.
local Vec = {}
Vec.__index = Vec
function FVector(x, y, z) return setmetatable({ x = x, y = y, z = z }, Vec) end
function Vec.__add(a, b) return FVector(a.x+b.x, a.y+b.y, a.z+b.z) end
function Vec.__sub(a, b) return FVector(a.x-b.x, a.y-b.y, a.z-b.z) end
function Vec.__mul(a, b) return FVector(a.x*b, a.y*b, a.z*b) end
function Vec.__div(a, b) return FVector(a.x/b, a.y/b, a.z/b) end
function Vec:Length() return math.sqrt(self.x*self.x + self.y*self.y + self.z*self.z) end
function FRotator(p, y, r) return { pitch=p, yaw=y, roll=r } end
local Cache = {}
function Require(path)
	if not Cache[path] then Cache[path] = assert(loadfile("MyProject/" .. path))() end
	return Cache[path]
end
local function Equal(a, b, message)
	assert(a == b, (message or "mismatch") .. ": " .. tostring(a) .. " ~= " .. tostring(b))
end
local function Near(a, b) assert((a-b):Length() < 0.01, "position mismatch") end
local function Graph()
	return setmetatable({ Bools={}, Floats={} }, { __index = function(_, key)
		if key == "SetBool" then return function(self, k, v) self.Bools[k]=v end end
		if key == "SetFloat" then return function(self, k, v) self.Floats[k]=v end end
		return function() return Graph() end
	end })
end
local function Actor(at)
	local a = { Location=at, Rotation=FRotator(0,0,0), Velocity=FVector(0,0,0), Scale=FVector(1,1,1) }
	function a:IsValid() return not self.Destroyed end
	function a:Destroy() self.Destroyed=true end
	function a:SetText(text) self.Text=text end
	function a:SetEffectMaterial() end
	function a:SetEffectColor() end
	function a:SetMaterialTint() end
	function a:SetCollisionEnabled() end
	function a:CreateAnimGraph() return Graph() end
	return a
end
local Values, Actors, Tasks = {}, {}, {}
local Engine = {}
function Engine.GetGameValue(k, default) if Values[k] == nil then return default end; return Values[k] end
function Engine.SetGameValue(k, v) assert(type(v) == "number", "GameValue only accepts numbers"); Values[k]=v end
function Engine.GetActorByName(name) return Actors[name] end
function Engine.SpawnMesh(_, at) return Actor(at) end
function Engine.SpawnSkeletalMesh(_, at) return Actor(at) end
function Engine.SpawnText(text, at) local a=Actor(at); a.Text=text; return a end
function Engine.FindNavPath(goal) return "Success", {goal} end
function Engine.MoveToLocation() return "Success" end
function Engine.StartCameraShake() end
function Engine.StartHitStop() end
function Engine.GetViewportSize() return 1920,1080 end
function Engine.WorldToHUD() return 960,540 end
function Engine.LineTrace() return nil end
function wait(seconds) return coroutine.yield(seconds) end
function Engine.StartCoroutine(fn)
	local co=coroutine.create(fn)
	local ok, delay=coroutine.resume(co)
	assert(ok, delay)
	if coroutine.status(co) ~= "dead" then Tasks[#Tasks+1]={ Co=co, Delay=delay or 0 } end
end
local function Advance(dt)
	for index=#Tasks,1,-1 do
		local task=Tasks[index]
		task.Delay=task.Delay-dt
		if task.Delay <= 0 then
			local ok, delay=coroutine.resume(task.Co)
			assert(ok, delay)
			if coroutine.status(task.Co)=="dead" then table.remove(Tasks,index) else task.Delay=delay or 0 end
		end
	end
end
for _, name in ipairs({"Layout","Turrets","Champion","Minions","Bot","Player","HUD","FX","Balance","Progression","Controls","Vision"}) do
	assert(loadfile("MyProject/Content/Scripts/GarenDemo" .. name .. ".lua"))
end
local Layout=Require("Content/Scripts/GarenDemoLayout.lua")
local M=Require("Content/Scripts/GarenDemoMinions.lua")
local T=Require("Content/Scripts/GarenDemoTurrets.lua")
local V=Require("Content/Scripts/GarenDemoVision.lua")
local Champion=Require("Content/Scripts/GarenDemoChampion.lua")
local function Reset()
	V.Clear()
	T.Clear(); M.Clear()
	Values, Actors, Tasks = {}, {}, {}
	M.Init(Engine); T.Init(Engine,M)
end
local function Structure(team, kind)
	for _, s in ipairs(T.List) do if s.Team==team and s.Kind==kind then return s end end
end
local function NewChampion(team)
	local a=Actor(FVector(0,0,219))
	a.Name=team=="Blue" and "GarenPlayer" or "GarenBot"
	Actors[a.Name]=a
	local state={}
	local c=Champion(Engine,a,state,{Team=team,Enemy=team=="Blue" and "GarenBot" or "GarenPlayer",Controlled=false})
	c.Begin()
	return c,a,state
end
local function NewMinion(team, at)
	local m={ Team=team, Actor=Actor(at), Graph=Graph(), HP=M.MaxHP }
	M.List[#M.List+1]=m
	return m
end

Reset()
for _, team in ipairs({"Blue","Red"}) do
	local c,a,s=NewChampion(team)
	Near(c.Feet(), Layout.Fountains[team]+FVector(0,0,2))
	assert(c.InFountain())
	a.Location=Layout.Bases[team]+FVector(0,0,s.HalfHeight)
	assert(not c.InFountain(), "nexus must not heal")
	s.HP=500; s.LastDamagedAt=0; c.Tick(0.1); Equal(c.HP(),500)
	assert(c.Recall()); c.Tick(8.1)
	Near(c.HomeLocation(),a.Location)
	Equal(s.RecallEnd,nil)
	Engine.SetGameValue("GarenDemo."..team..".PendingDamage",2000)
	c.Tick(0.1); assert(c.IsDead())
	Equal(Values["GarenDemo."..(team=="Blue" and "Red" or "Blue")..".Kills"] or 0,0,"environmental death is not a champion kill")
	c.Tick(6.1); assert(not c.IsDead()); Near(c.HomeLocation(),a.Location)
end
print("PASS fountain spawn, nexus no-heal, recall and respawn for both teams")

Reset()
local blue=Structure("Blue","Turret")
local nexus=Structure("Blue","Nexus")
assert(not T.Attackable(nexus)); Equal(T.Damage(nexus,9999),false); Equal(nexus.HP,nexus.MaxHP)
local red=Actor(blue.Location+FVector(600,0,225)); red.Name="GarenBot"; Actors.GarenBot=red
Engine.SetGameValue("GarenDemo.Red.Alive",1)
local minion=NewMinion("Red",blue.Location+FVector(500,0,0))
T.Tick(0.01); Equal(blue.Target.Minion,minion,"minion priority")
T.Tick(0.4); Equal(minion.HP,320,"projectile damage")
T.OnChampionDamage("Red","Blue"); T.Tick(1.2)
Equal(blue.Target.Team,"Red","champion aggro overrides minion")
T.Tick(0.4); Equal(Values["GarenDemo.Red.PendingDamage"],150)
red.Location=blue.Location+FVector(T.Range+500,0,0)
T.Tick(0.01); Equal(blue.Target.Minion,minion,"out of range champion dropped")
T.Damage(blue,9999); assert(not T.Alive(blue)); assert(T.Attackable(nexus))
T.Tick(2); Equal(blue.Target,nil,"destroyed turret stops attacking")
Equal(T.Pick("Red",blue.Location),nil,"dead turret cannot be picked")
T.Damage(nexus,9999); Equal(T.Winner,"Red"); Equal(Values["GarenDemo.Winner"],2)
T.Tick(0.1); Equal(#T.Shots,0)
local hp=Structure("Red","Turret").HP
T.Damage(Structure("Red","Turret"),100); Equal(Structure("Red","Turret").HP,hp)
print("PASS target priority, aggro, projectiles, destruction, protected nexus, defeat and combat stop")

Reset()
local c,a,s=NewChampion("Blue")
assert(c.Learn("Q"))
local turret=Structure("Red","Turret")
a.Location=turret.Location+FVector(T.Radius+100,0,s.HalfHeight)
assert(c.AttackTurret(turret)); c.Tick(0.01); Advance(0.36)
Equal(turret.HP,turret.MaxHP-66,"champion basic attack turret")
assert(c.CastQ()); c.Tick(0.01); Advance(0.36)
Equal(turret.HP,turret.MaxHP-66-129,"Q empowered tower attack")
c.StopAttack(); Equal(s.TargetTurret,nil)
T.Damage(turret,9999)
T.Damage(Structure("Red","Nexus"),9999)
Equal(T.Winner,"Blue"); Equal(Values["GarenDemo.Winner"],1)
local time=c.Now(); c.Tick(10); Equal(c.Now(),time,"game time frozen")
print("PASS champion turret attacks, Q, target clear, victory and frozen time")

Reset()
-- 실제 미니언 모듈로 웨이브 생성과 포탑 공격까지 실행한다.
M.Tick(5.1); Equal(#M.List,12)
Equal(M.List[1].Kind,"Melee"); Equal(M.List[4].Kind,"Ranged")
M.Clear(); M.Tick(30); M.Clear(); M.Tick(30); Equal(#M.List,14)
local siege=M.List[7]
Equal(siege.Kind,"Siege")
M.List={siege}
assert(#siege.Route==4 and siege.RouteIndex==1)
local target=Structure(siege.Team=="Blue" and "Red" or "Blue","Turret")
siege.Actor.Location=target.Location+FVector(600,0,0)
M.Tick(0.6); Equal(siege.Target.Kind,"Turret")
Advance(0.5)
for _=1,35 do Advance(1/60) end
Equal(target.HP,target.MaxHP-40,"minion attacks turret")
T.Damage(target,9999); T.Damage(Structure(target.Team,"Nexus"),9999)
local position=siege.Actor.Location
M.Tick(20); Near(siege.Actor.Location,position)
T.Clear(); Equal(#T.List,0); Equal(#T.Shots,0); Equal(T.Winner,nil)
Reset(); Equal(Values["GarenDemo.Winner"],0); assert(T.Attackable(Structure("Red","Turret")))
print("PASS minion route, siege turret attack, game-over freeze and session reset")

-- 실제 봇 스크립트의 콜백을 별도 환경에서 구동한다.
local env=setmetatable({ script_state={}, obj=Actor(FVector(0,0,219)) }, {__index=function(_,key) return Engine[key] or _G[key] end})
Actors.GarenBot=env.obj
assert(loadfile("MyProject/Content/Scripts/GarenDemoBot.lua","t",env))()
env.BeginPlay()
env.Tick(1.1)
Equal(env.script_state.AttackTarget,false,"bot waits for minion escort")
local objective=Structure("Blue","Turret")
NewMinion("Red",objective.Location+FVector(700,0,0))
env.Tick(0.4)
Equal(env.script_state.TargetTurret,objective,"bot pushes with escort")
env.obj.Location=objective.Location+FVector(700,0,225)
M.List={}
T.Tick(0.1)
env.Tick(0.4)
Equal(env.script_state.Mode,"EvadeTurret"); Equal(env.script_state.AttackTarget,false)
print("PASS bot escort push and turret retreat")

Reset()
blue=Structure("Blue","Turret")
red=Actor(blue.Location+FVector(600,0,225)); Actors.GarenBot=red
Engine.SetGameValue("GarenDemo.Red.Alive",1)
T.Tick(0.01); Equal(#T.Shots,1)
T.Damage(blue,9999); T.Tick(0.4)
Equal(Values["GarenDemo.Red.PendingDamage"] or 0,0,"destroyed turret cancels in-flight shot")
Equal(#T.Shots,0)
print("PASS in-flight shot cleanup on turret destruction")

Reset()
c,a,s=NewChampion("Blue")
local enemy,enemyActor=NewChampion("Red")
a.Location=FVector(0,0,219); enemyActor.Location=FVector(100,0,219)
assert(c.AttackEnemy()); c.Tick(0.01); Advance(0.36); enemy.Tick(0.01)
Engine.SetGameValue("GarenDemo.Red.PendingDamage",9999)
enemy.Tick(0.01); Equal(Values["GarenDemo.Blue.Kills"],1,"recent champion hit receives kill credit")

-- HUD 갱신 간격 사이에 승패가 결정되어 게임 시간이 멈추는 경계 사례.
local widgets={}
local allowed={}
local asset=assert(io.open("MyProject/Content/UI/GarenDemo/GarenDemoHUD.widget","rb"))
for name in asset:read("*a"):gmatch('"WidgetName":%s*"([^"]+)"') do allowed[name]=true end
asset:close()
local widget={}
function widget:IsValid() return true end
function widget:Find(name)
	assert(allowed[name],"Missing HUD asset widget: "..name)
	if not widgets[name] then
		local item={}
		function item:SetText(v) self.Text=v end
		function item:SetPercent(v) self.Percent=v end
		function item:SetPosition(x,y) self.X,self.Y=x,y end
		function item:SetColor() end
		widgets[name]=item
	end
	return widgets[name]
end
s.HUDWidget=widget; s.HUDRefs={}; s.HUDText={}
local HUD=Require("Content/Scripts/GarenDemoHUD.lua")(Engine)
HUD.Update(s,c)
assert(s.HUDNextUpdate>c.Now())
Engine.SetGameValue("GarenDemo.Winner",1)
HUD.Update(s,c)
Equal(widgets.RespawnText.Text,"승리!","victory display bypasses frozen HUD clock")
Engine.SetGameValue("GarenDemo.Winner",2)
HUD.Update(s,c)
Equal(widgets.RespawnText.Text,"패배")
print("PASS champion kill attribution and victory/defeat HUD with frozen clock")
T.Clear(); M.Clear()

-- 성장/랭크 제한과 아이템의 실제 챔피언 능력치 연결.
Reset()
c,a,s=NewChampion("Blue")
Equal(c.Level(),1); Equal(c.SkillPoints(),1); Equal(c.Rank("Q"),0)
assert(not c.CastQ()); assert(not c.Learn("R")); assert(c.Learn("Q")); assert(not c.Learn("Q"))
assert(c.Buy(1)); Equal(c.Gold(),150); Equal(c.Stats.AttackDamage,76)
assert(not c.Buy(2),"insufficient gold")
assert(c.Sell(1)); Equal(c.Gold(),395); Equal(c.Stats.AttackDamage,66)
assert(c.Buy(3)); Equal(c.Stats.MoveSpeed,365*1.8)
s.Gold=500; assert(not c.Buy(3),"boots are unique")
a.Location=FVector(0,0,219); assert(not c.Buy(1),"shop requires fountain")
Engine.SetGameValue("GarenDemo.Blue.PendingXP",280)
c.Tick(0.01); Equal(c.Level(),2); Equal(c.SkillPoints(),1)
assert(not c.Learn("Q"),"rank two requires level three"); assert(c.Learn("E"))
Engine.SetGameValue("GarenDemo.Blue.PendingXP",380+480+580+680)
c.Tick(0.01); Equal(c.Level(),6); assert(c.Learn("R")); assert(not c.Learn("R"))
Engine.SetGameValue("GarenDemo.Blue.PendingXP",100000)
c.Tick(0.01); Equal(c.Level(),18); Equal(c.XP(),0)
local oldHP=c.Stats.MaxHP
c.Reload(); Equal(c.Stats.MaxHP,oldHP,"reload preserves growth and items")
print("PASS level growth, level cap, skill rank gates, item purchase/sale/unique boots and reload")

Reset()
c,a,s=NewChampion("Blue"); enemy,enemyActor=NewChampion("Red")
a.Location=FVector(0,0,219); enemyActor.Location=FVector(100,0,219)
assert(c.Learn("Q")); assert(c.CastQ()); Equal(c.Cooldown("Q"),8)
assert(c.AttackEnemy()); c.Tick(0.01); Advance(0.36)
Equal(Values["GarenDemo.Red.SilencedUntil"],1.51)
assert(enemy.Learn("E")); assert(not enemy.CastE(),"silence blocks spells")
assert(enemy.CanCast("D"),"silence does not block summoner spells")
enemy.Tick(1.6); assert(enemy.CastE()); Equal(enemy.Cooldown("E"),12)
assert(not enemy.CastE(),"cannot cancel E in first second")
enemy.Tick(1.1); assert(enemy.CastE()); assert(not enemy.IsSpinning())
assert(math.abs(enemy.Cooldown("E")-9)<0.001)
Equal(c.Stats.Cooldowns.D,180); Equal(c.Stats.Cooldowns.F,300)
print("PASS original-duration cooldowns, Q silence, summoner exception and E cancellation")

Reset()
c,a,s=NewChampion("Blue"); assert(c.Learn("W"))
a.Location=FVector(0,0,219)
local before=c.HP()
Engine.SetGameValue("GarenDemo.Blue.PendingTrueDamage",100); c.Tick(0.01)
Equal(c.HP(),before-100,"true damage bypasses armor")
assert(c.CastW()); before=c.HP()
Engine.SetGameValue("GarenDemo.Blue.PendingDamage",100); c.Tick(0.01)
assert(c.HP()>before-1,"W shield absorbs mitigated physical damage")
print("PASS armor, true damage and W shield")

Reset()
c,a,s=NewChampion("Blue")
local minion=NewMinion("Red",a.Location+FVector(150,0,0)); minion.Kind="Melee"
M.Damage(minion,10000,"Blue"); c.Tick(0.01)
Equal(c.XP(),60); Equal(c.Gold(),521); Equal(s.CS,1)
local gold=c.Gold()
minion=NewMinion("Red",a.Location+FVector(150,0,0)); minion.Kind="Ranged"
M.Damage(minion,10000); c.Tick(0.01)
Equal(c.XP(),89); Equal(c.Gold(),gold,"nearby XP without last-hit gold")
M.Damage(minion,10000,"Blue"); c.Tick(0.01); Equal(c.XP(),89,"no duplicate death rewards")
local nearby=NewMinion("Red",a.Location+FVector(200,0,0))
assert(c.AttackMove(a.Location+FVector(5000,0,0),true)); c.Tick(0.01)
Equal(s.TargetMinion,nearby,"attack move acquires nearby minion even for distant cursor")
c.StopAttack(); Equal(s.AttackMoveGoal,nil)
print("PASS last-hit gold, nearby XP, no duplicate rewards and attack move acquisition")

local Controls=Require("Content/Scripts/GarenDemoControls.lua")
local settings={}; Controls.Init(settings)
assert(Controls.Rebind(settings,"Stop","Q")); Equal(settings.Keys.Stop,"Q"); Equal(settings.Keys.Q,"S")
assert(not Controls.Rebind(settings,"Stop","escape"))
local goal,inside=Controls.MapToWorld(Engine,1764,924)
assert(inside); Near(goal,FVector(-500,-1500,-8))
Engine.GetViewportSize=function() return 1280,720 end
goal,inside=Controls.MapToWorld(Engine,1176,616)
assert(inside); Near(goal,FVector(-500,-1500,-8))
local _,outside=Controls.MapToWorld(Engine,1,1); Equal(outside,false)
Engine.GetViewportSize=function() return 1920,1080 end
print("PASS key swapping and minimap coordinate conversion at 1080p and 720p")

Reset()
c,a,s=NewChampion("Blue"); enemy,enemyActor=NewChampion("Red")
a.Location=FVector(0,0,219); enemyActor.Location=FVector(10000,10000,219)
V.Init(Engine,M,T)
assert(not c.VisibleEnemy()); assert(not c.AttackEnemy(),"hidden champion cannot be targeted")
enemyActor.Location=FVector(1000,0,219); M.Clock=M.Clock+0.2
assert(c.VisibleEnemy())
local oldTrace=Engine.LineTrace
Engine.LineTrace=function(from,to) return {ImpactPoint=from+(to-from)*0.5} end
M.Clock=M.Clock+0.2; assert(not c.VisibleEnemy(),"wall occludes vision")
Engine.LineTrace=oldTrace; M.Clock=M.Clock+0.2
Engine.SetGameValue("GarenDemo.Blue.Alive",0)
assert(not c.VisibleEnemy(),"dead champion grants no vision")
NewMinion("Blue",FVector(900,0,-8)); M.Clock=M.Clock+0.2; assert(c.VisibleEnemy(),"allied minion grants vision")
print("PASS hidden targets, wall occlusion and allied shared vision")

-- 실제 플레이어 입력 코드와 HUD 에셋으로 메뉴, 강화, 미니맵 이동을 구동한다.
Reset()
local Pressed,Down={},{}
local MouseX,MouseY,Left,Right=0,0,false,nil
Engine.IsKeyPressed=function(k) return Pressed[k] or Pressed[string.lower(k)] or false end
Engine.IsKeyDown=function(k) return Down[k] or false end
Engine.IsLeftMouseButtonPressed=function() return Left end
Engine.ConsumeCursorClick=function() local click=Right; Right=nil; if click then return click[1],click[2] end end
Engine.GetMousePosition=function() return MouseX,MouseY end
Engine.GetMouseCaptureMode=function() return "NoCapture" end
Engine.IsWorldClickEnabled=function() return false end
Engine.SetWorldClickEnabled=function() return true end
Engine.SetMouseCaptureMode=function() return true end
Engine.SetIgnoreMoveInput=function() end
Engine.SetIgnoreLookInput=function() end
Engine.IsPlayerControlled=function() return true end
Engine.CreateWidget=function() return widget end
Engine.ScreenToWorldRay=function() return FVector(0,0,1000),FVector(0,0,-1) end
function widget:AddToViewport() end
local playerEnv=setmetatable({script_state={},obj=Actor(FVector(0,0,219))},{__index=function(_,k) return Engine[k] or _G[k] end})
Actors.GarenPlayer=playerEnv.obj
assert(loadfile("MyProject/Content/Scripts/GarenDemoPlayer.lua","t",playerEnv))()
playerEnv.BeginPlay()
local function Input(keys,down,left,x,y,right)
	Pressed,Down,Left=keys or {},down or {},left or false
	MouseX,MouseY,Right=x or 0,y or 0,right
	playerEnv.Tick(0.06)
	Pressed,Down,Left={},{},false
end
Input({Q=true},{ctrl=true}); Equal(playerEnv.script_state.Ranks.Q,1)
Input({P=true}); assert(playerEnv.script_state.ShopOpen)
Input({["1"]=true}); Equal(playerEnv.script_state.Inventory[1],"Sword")
Input({escape=true}); assert(not playerEnv.script_state.ShopOpen)
Input({escape=true}); assert(playerEnv.script_state.SettingsOpen)
Input(nil,nil,true,650,692); Equal(playerEnv.script_state.QuickCast,false)
Input(nil,nil,true,650,385); Equal(playerEnv.script_state.Rebinding,"Q")
Input({Z=true}); Equal(playerEnv.script_state.Keys.Q,"Z")
Input({escape=true}); assert(not playerEnv.script_state.SettingsOpen)
Input({Z=true}); Equal(playerEnv.script_state.AimAction,"Q")
Input(nil,nil,true,600,600); Equal(playerEnv.script_state.AimAction,nil); assert(playerEnv.script_state.QReadyAt>0)
Input(nil,nil,false,0,0,{1764,924})
assert(playerEnv.script_state.UseNav,"minimap click issues movement")
HUD.UpdateWorld(playerEnv.script_state,{
	Now=function() return 1 end,IsDead=function() return false end,HP=function() return 690 end,
	Stats={MaxHP=690},LastDamagedAt=function() return 0 end,Enemy=function() return nil end,
	EnemyHP=function() return 690 end,EnemyMaxHP=function() return 690 end,VisibleEnemy=function() return false end,
	EnemyAlive=function() return false end,
},playerEnv.obj,M,0.016)
Equal(widgets.MapEnemy.X,-1000,"enemy minimap marker hidden")
print("PASS player skill allocation, shop, settings, rebind, normal cast, minimap movement and actual HUD widget names")

-- 롤 스타일 상점: 선택과 구매 분리, 상세 정보, 더블클릭, 판매, 검색과 소비 아이템.
local Shop=Require("Content/Scripts/GarenDemoShop.lua")
local ps=playerEnv.script_state
ps.Gold=1000
Input({P=true}); assert(ps.ShopOpen)
Input(nil,nil,true,910,405)
Equal(ps.ShopSelected,4); Equal(ps.Gold,1000,"single click only selects")
Equal(widgets.ShopDetailName.Text,"강철 방패")
assert(widgets.ShopDetailStats.Text:find("방어력"))
Input(nil,nil,true,1314,795)
Equal(ps.Inventory[2],"Shield"); Equal(ps.Gold,650)
Input(nil,nil,true,1026,405)
Input(nil,nil,true,1026,405)
Equal(ps.Inventory[3],"Potion"); Equal(ps.Gold,600,"double click buys potion")
Input(nil,nil,true,672,766)
Equal(ps.ShopInventorySlot,3)
Input(nil,nil,true,964,815)
Equal(#ps.Inventory,2); Equal(ps.Gold,635,"selected inventory item sells for 70 percent")
Input({["5"]=true}); Equal(ps.Inventory[3],"Potion")
Input(nil,nil,true,600,260); assert(ps.ShopSearching)
Input({S=true}); Input({W=true}); Input({O=true}); Input({R=true}); Input({D=true})
Equal(ps.ShopSearch,"sword"); Equal(#Shop.List(ps),1)
Equal(Shop.List(ps)[1],1)
assert(not ps.SettingsOpen,"O types into search instead of opening settings")
Input({enter=true}); assert(not ps.ShopSearching)
ps.ShopSearch=""; ps.ShopTab="Consumable"; Equal(Shop.List(ps)[1],5)
ps.ShopTab="All"; ps.ShopCategory="Defense"; Equal(#Shop.List(ps),2)
Input({P=true}); assert(not ps.ShopOpen)
playerEnv.obj.Location=FVector(0,0,219)
ps.HP=500; ps.LastDamagedAt=ps.Clock
Input({["3"]=true})
Equal(#ps.Inventory,2); assert(ps.PotionUntil>ps.Clock)
local healed=ps.HP
playerEnv.Tick(1)
assert(math.abs(ps.HP-healed-10)<0.001,"potion restores ten health per second")
print("PASS shop selection/details, shield purchase, double-click potion purchase, selling, search/filter and potion use")

Reset()
c,a,s=NewChampion("Blue")
assert(c.Buy(4)); Equal(c.Stats.Armor,53); Equal(c.Stats.MaxHP,740)
assert(c.Sell(1)); Equal(c.Stats.Armor,38); Equal(c.Stats.MaxHP,690)
s.Gold=500; assert(c.Buy(5)); assert(not c.UseItem(1),"full health does not consume potion")
Equal(#s.Inventory,1)
a.Location=FVector(0,0,219); s.HP=400; s.LastDamagedAt=0
assert(c.UseItem(1)); Equal(#s.Inventory,0)
s.Inventory={"Potion"}; assert(not c.UseItem(1),"active potion cannot be stacked"); Equal(#s.Inventory,1)
Engine.SetGameValue("GarenDemo.Blue.PendingDamage",10000)
c.Tick(0.1); assert(c.IsDead()); Equal(c.PotionIn(),0,"death clears potion regeneration")
print("PASS shield stat removal, full-health/active potion guards and potion cancellation on death")
V.Clear(); T.Clear(); M.Clear()
print("All GarenDemo gameplay tests passed.")
