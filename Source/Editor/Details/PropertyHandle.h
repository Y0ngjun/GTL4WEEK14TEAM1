#pragma once

#include "Containers/Array.h"

class UObject;
class FProperty;

// 값 읽기 결과 (UE FPropertyAccess::Result)
namespace FPropertyAccess
{
	enum Result
	{
		Success,        // 모든 객체의 값이 같다
		MultipleValues, // 객체마다 값이 다르다. Out에는 첫 객체의 값이 들어 있다
		Fail,           // 읽을 객체가 없다
	};
}

// 한 프로퍼티를 객체 N개에 대해 한꺼번에 다룬다 (UE IPropertyHandle).
// 단일 선택은 N=1일 뿐이므로, 위젯은 이 핸들만 받으면 단일·다중 선택을 한 벌의 코드로 그린다.
class FPropertyHandle
{
public:
	FPropertyHandle(const FProperty& InProperty, const TArray<UObject*>& InObjects, const TArray<void*>& InValuePtrs)
	    : Property(InProperty), Objects(InObjects), ValuePtrs(InValuePtrs)
	{
	}

	const FProperty& GetProperty() const { return Property; }
	const TArray<UObject*>& GetObjects() const { return Objects; }
	const TArray<void*>& GetValuePtrs() const { return ValuePtrs; }
	int32 GetNumValues() const { return ValuePtrs.Num(); }

	// Get(ValuePtr)로 값을 읽고 Equal로 첫 값과 비교한다.
	template <typename T, typename FGet, typename FEqual>
	FPropertyAccess::Result GetValue(T& Out, FGet Get, FEqual Equal) const
	{
		if (ValuePtrs.IsEmpty())
			return FPropertyAccess::Fail;
		Out = Get(ValuePtrs[0]);
		for (int32 Index = 1; Index < ValuePtrs.Num(); ++Index)
			if (!Equal(Get(ValuePtrs[Index]), Out))
				return FPropertyAccess::MultipleValues;
		return FPropertyAccess::Success;
	}

	// 모든 객체에 같은 값을 쓴다. Set(ValuePtr)가 한 객체의 값을 바꾼다.
	// PostEditChangeProperty와 Undo 기록은 지금처럼 호출하는 쪽(프로퍼티 행)이 맡는다.
	template <typename FSet>
	void SetValue(FSet Set) const
	{
		for (void* ValuePtr : ValuePtrs)
			Set(ValuePtr);
	}

private:
	const FProperty& Property;
	const TArray<UObject*>& Objects;
	const TArray<void*>& ValuePtrs;
};
