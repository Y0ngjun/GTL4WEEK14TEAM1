-- 맵 좌표는 HUD 미니맵과 같은 월드 축(+X=위, +Y=오른쪽)을 쓴다.
-- 우물은 챔피언 전용, 기존 넥서스 위치는 미니언 출발/도착점으로 유지한다.
return {
	Fountains = {
		Blue = FVector(-15000, -16000, -8),
		Red = FVector(14300, 13200, -8),
	},
	Bases = {
		Blue = FVector(-13000, -13000, -8),
		Red = FVector(11800, 11800, -8),
	},
	-- 미드 외곽 포탑. Rift는 단일 메시이므로 파괴 후에도 맵 외형은 남는다.
	Turrets = {
		{ Team = "Blue", Location = FVector(-3100, -4700, -8) },
		{ Team = "Red", Location = FVector(6900, 4300, -8) },
	},
	-- 포탑 중심을 관통하지 않고 사거리 안을 지나가는 미드 경로(Blue → Red).
	MidLane = {
		FVector(-3900, -3900, -8), FVector(1000, 0, -8), FVector(6100, 5100, -8),
	},
}
