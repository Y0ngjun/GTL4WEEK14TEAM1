-- 최대 피킹 처리 거리
local TraceDistance = 100000.0

function BeginPlay ()
    -- 커서/우클릭 설정 상태 체크
    script_state.bPickingReady = false

    -- 월드 클릭 가능 설정
    if not SetWorldClickEnabled(true) then
        print("[Landscape Pick Lua] 우클릭 피킹 설정 실패")
        return
    end
    -- PIE창 마우스 캡처 불가 설정
    if not SetMouseCaptureMode("NoCapture") then
        SetWorldClickEnabled(false)
        print("[Landscape Pick Lua] 캡쳐 모드: NoCapture 설정 실패")
        return
    end
    -- 마우스 커서 가시화/우클릭 설정
    SetShowMouseCursor(true)
    SetIgnoreLookInput(true)
    script_state.bPickingReady = true
end

function Tick (dt)
    -- 피킹 가능한 상태일때만 Tick 호출
	if not script_state.bPickingReady then
        return
    end
    -- 뷰포트 내의 적절한 좌표 소비
    local x,y = ConsumeCursorClick()
    if x == nil or y == nil then
        return
    end
    -- 클릭 좌표 기반 월드 레이
    local origin, direction = ScreenToWorldRay(x,y)
    if origin == nil or direction == nil then
        return
    end
    -- 월드 레이 트레이스를 통해 비지블 상태인 오브젝트 피킹
    local hit = LineTrace(origin,origin+direction*TraceDistance,"Visibility")
    if hit == nil or hit.Component == nil then
        return
     end
     -- 랜드스케이프컴포넌트만 피킹 가능
     if not hit.Component:IsA("ULandscapeComponent") then
        return
    end
    -- 레이트레이스 힛 결과 좌표, 노말 벡터 출력
    local point = hit.ImpactPoint
    local normal = hit.ImpactNormal
    print(string.format("[Landscape Pick] ImpactPoint=(%.2f, %.2f, %.2f) ImpactNormal=(%.3f, %.3f, %.3f)",
        point.x, point.y, point.z, normal.x, normal.y, normal.z))
    -- 힛 결과 좌표로 이동 요청
    MoveToLocation(point)
end
