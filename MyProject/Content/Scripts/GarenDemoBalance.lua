-- PC 가렌의 기본 전투 규칙. W 쿨타임은 Riot 25.11 변경값을 기준으로 고정한다.
-- https://www.leagueoflegends.com/en-ph/news/game-updates/patch-25-11-notes/
-- 원작의 룬/치명타/강인함/복잡한 아이템 효과는 이 데모에서 사용하지 않는다.
return {
	Cooldowns = { Q={8,8,8,8,8}, W={22,19.5,17,14.5,12}, E={9,8.25,7.5,6.75,6}, R={120,100,80}, D={180}, F={300} },
	QDamage={30,60,90,120,150}, QSpeedDuration={1,1.65,2.3,2.95,3.6},
	WDuration={2,2.75,3.5,4.25,5}, WShield={65,85,105,125,145},
	EDamage={4,8,12,16,20}, ERatio={0.32,0.34,0.36,0.38,0.40},
	RDamage={150,300,450}, RMissing={0.25,0.30,0.35},
	Items = {
		{ Id="Sword", Name="롱소드", Short="검", Cost=350, Attack=10, Category="Attack", Search="sword long attack", Description="날카롭게 벼린 기본 무기.\n기본 공격과 공격력 계수 스킬을 강화합니다." },
		{ Id="Crystal", Name="루비 수정", Short="수정", Cost=400, Health=150, Category="Defense", Search="ruby crystal health", Description="생명력이 깃든 붉은 수정.\n최대 체력이 150 증가합니다." },
		{ Id="Boots", Name="장화", Short="장화", Cost=300, Move=25, Unique=true, Category="Utility", Search="boots speed move", Description="가볍고 튼튼한 기본 장화.\n이동 속도가 증가합니다.\n한 개만 보유할 수 있습니다." },
		{ Id="Shield", Name="강철 방패", Short="방패", Cost=350, Armor=15, Health=50, Category="Defense", Search="shield armor defence defense", Description="단단한 강철로 만든 방패.\n방어력과 최대 체력이 증가합니다.\n물리 공격을 더 오래 버틸 수 있습니다." },
		{ Id="Potion", Name="체력 물약", Short="물약", Cost=50, Heal=150, Duration=15, Category="Consumable", Search="potion heal health consumable", Description="사용 시 15초 동안\n체력을 150 회복합니다.\n\n상점을 닫고 소지품을 클릭하거나\n숫자 키(1~5)로 사용합니다." },
	},
}
