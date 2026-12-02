#include "EnginePCH.h"
#include "Editor/Details/DetailsPrivate.h"

// 프로퍼티 타입별 값 위젯과 다중 선택 편집 (UE PropertyEditor 모듈의 값 위젯 부분).
namespace DetailsPrivate
{
	TMap<const UScriptStruct*, FPropertyEditor::FStructDrawer>& GetStructDrawers()
	{
		static TMap<const UScriptStruct*, FPropertyEditor::FStructDrawer> Drawers;
		return Drawers;
	}

	// TSubclassOf 콤보박스. 여러 객체를 선택했으면 모두 같은 값으로 바꾼다.
	bool DrawClassPicker(const char* Label, const FClassProperty& Property, const TArray<void*>& ValuePtrs)
	{
		if (!Property.MetaClass || ValuePtrs.IsEmpty())
		{
			ImGui::TextDisabled("(No class info)");
			return false;
		}

		UClass* Current = FClassProperty::GetPropertyValue(ValuePtrs[0]);
		bool bMixed = false;
		for (void* Ptr : ValuePtrs)
		{
			if (FClassProperty::GetPropertyValue(Ptr) != Current)
			{
				bMixed = true;
				break;
			}
		}

		bool bChanged = false;
		auto SetAll = [&](UClass* NewClass)
		{
			for (void* Ptr : ValuePtrs)
				FClassProperty::GetPropertyValue(Ptr) = NewClass;
			bChanged = true;
		};

		const FString Preview = bMixed ? "Multiple Values" : (Current ? Current->Name : "None");
		if (ImGui::BeginCombo(Label, Preview.c_str()))
		{
			const bool bNoneSelected = !bMixed && !Current;
			if (ImGui::Selectable("None", bNoneSelected) && !bNoneSelected)
				SetAll(nullptr);

			// GetDerivedClasses는 부모 클래스를 포함하지 않으므로 직접 넣는다.
			TArray<UClass*> Classes;
			Classes.Add(Property.MetaClass);
			GetDerivedClasses(Property.MetaClass, Classes);
			std::sort(Classes.begin(), Classes.end(),
			          [](const UClass* A, const UClass* B)
			          { return A->Name < B->Name; });

			for (UClass* Class : Classes)
			{
				// 추상 클래스는 생성자가 없으므로 고를 수 없게 한다.
				if (!Class->Constructor)
					continue;

				const bool bSelected = !bMixed && Class == Current;
				if (ImGui::Selectable(Class->Name.c_str(), bSelected) && !bSelected)
					SetAll(Class);
				if (bSelected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		return bChanged;
	}

	// 프로퍼티 타입에 맞는 위젯 하나를 그린다. 값이 바뀌면 true
	// UE도 FProperty는 위젯을 모르고, 에디터(PropertyEditor 모듈)가 CastField로 타입을 보고 위젯을 고른다.
	bool DrawPropertyValue(UObject* Object, const FProperty& Property, void* ValuePtr, const char* Label, ImFont* CustomFont, const FPropertyMeta* MetaOverride)
	{
		auto MetaOf = [MetaOverride](const FNumericProperty& Numeric) -> const FPropertyMeta&
		{
			return MetaOverride ? *MetaOverride : Numeric.Meta;
		};

		if (const FFloatProperty* FloatProperty = CastField<FFloatProperty>(&Property))
		{
			float* Value = &FloatProperty->GetPropertyValue(ValuePtr);
			const FDragSettings Drag = GetDragSettings(MetaOf(*FloatProperty), 0.1f);
			const bool bChanged = ImGui::DragFloat(Label, Value, Drag.Speed, Drag.Min, Drag.Max);
			if (bChanged)
				ClampToMeta(Value, 1, MetaOf(*FloatProperty));
			return bChanged;
		}
		if (const FIntProperty* IntProperty = CastField<FIntProperty>(&Property))
		{
			int32* Value = &IntProperty->GetPropertyValue(ValuePtr);
			const FPropertyMeta& Meta = MetaOf(*IntProperty);
			const FDragSettings Drag = GetDragSettings(Meta, 1.0f);
			const bool bChanged = ImGui::DragInt(Label, Value, Drag.Speed, ToIntBound(Drag.Min), ToIntBound(Drag.Max));
			if (bChanged && Meta.HasClamp())
			{
				*Value = ToIntBound(std::clamp(static_cast<float>(*Value), Meta.ClampMin, Meta.ClampMax));
			}
			return bChanged;
		}
		if (const FUInt32Property* UIntProperty = CastField<FUInt32Property>(&Property))
		{
			uint32* Value = &UIntProperty->GetPropertyValue(ValuePtr);
			const FPropertyMeta& Meta = MetaOf(*UIntProperty);
			const FDragSettings Drag = GetDragSettings(Meta, 1.0f);
			const uint32 Min = ToUIntBound(Drag.Min);
			const uint32 Max = Drag.Min < Drag.Max ? ToUIntBound(Drag.Max) : UINT_MAX;
			const bool bChanged = ImGui::DragScalar(Label, ImGuiDataType_U32, Value, Drag.Speed, &Min, &Max);
			if (bChanged && Meta.HasClamp())
			{
				*Value = ToUIntBound(std::clamp(static_cast<float>(*Value), Meta.ClampMin, Meta.ClampMax));
			}
			return bChanged;
		}
		if (const FVectorProperty* VectorProperty = CastField<FVectorProperty>(&Property))
		{
			FVector& Value = VectorProperty->GetPropertyValue(ValuePtr);
			const FDragSettings Drag = GetDragSettings(MetaOf(*VectorProperty), 0.1f);
			const bool bChanged = ImGui::DragFloat3(Label, Value.V, Drag.Speed, Drag.Min, Drag.Max);
			if (bChanged)
				ClampToMeta(Value.V, 3, MetaOf(*VectorProperty));
			return bChanged;
		}
		if (const FRotatorProperty* RotatorProperty = CastField<FRotatorProperty>(&Property))
		{
			FRotator& Value = RotatorProperty->GetPropertyValue(ValuePtr);
			// Transform의 Rotation과 같은 X/Y/Z 축 순서로 보여준다.
			float Euler[3] = {Value.Roll, Value.Pitch, Value.Yaw};
			const FDragSettings Drag = GetDragSettings(MetaOf(*RotatorProperty), 0.1f);
			if (ImGui::DragFloat3(Label, Euler, Drag.Speed, Drag.Min, Drag.Max))
			{
				ClampToMeta(Euler, 3, MetaOf(*RotatorProperty));
				Value.Roll = Euler[0];
				Value.Pitch = Euler[1];
				Value.Yaw = Euler[2];
				return true;
			}
			return false;
		}
		if (const FVector4Property* Vector4Property = CastField<FVector4Property>(&Property))
		{
			FVector4& Value = Vector4Property->GetPropertyValue(ValuePtr);
			const FDragSettings Drag = GetDragSettings(MetaOf(*Vector4Property), 0.1f);
			const bool bChanged = ImGui::DragFloat4(Label, &Value.X, Drag.Speed, Drag.Min, Drag.Max);
			if (bChanged)
				ClampToMeta(&Value.X, 4, MetaOf(*Vector4Property));
			return bChanged;
		}
		if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(&Property))
		{
			return ImGui::Checkbox(Label, &BoolProperty->GetPropertyValue(ValuePtr));
		}
		if (const FEnumProperty* EnumProperty = CastField<FEnumProperty>(&Property))
		{
			// UENUM: 이름 목록으로 콤보박스를 그린다. UMETA(Hidden) 항목은 목록에서 뺀다.
			const FEnumInfo* EnumInfo = EnumProperty->Enum;
			if (!EnumInfo)
			{
				ImGui::TextDisabled("(No enum info)");
				return false;
			}
			bool bChanged = false;
			const int64 Current = EnumProperty->GetValue(ValuePtr);
			const FString Preview = EnumInfo->ToName(Current);
			if (ImGui::BeginCombo(Label, Preview.c_str()))
			{
				for (const FEnumEntry& Entry : EnumInfo->Entries)
				{
					if (Entry.bHidden)
					{
						continue;
					}
					const bool bSelected = Entry.Value == Current;
					if (ImGui::Selectable(Entry.Name.c_str(), bSelected) && !bSelected)
					{
						EnumProperty->SetValue(ValuePtr, Entry.Value);
						bChanged = true;
					}
					if (bSelected)
					{
						ImGui::SetItemDefaultFocus();
					}
				}
				ImGui::EndCombo();
			}
			return bChanged;
		}
		if (const FColorProperty* ColorProperty = CastField<FColorProperty>(&Property))
		{
			FColor& C = ColorProperty->GetPropertyValue(ValuePtr);
			float V[4] = {C.R / 255.f, C.G / 255.f, C.B / 255.f, C.A / 255.f};
			if (ImGui::ColorEdit4(Label, V))
			{
				C = FColor(uint8(V[0] * 255.f + 0.5f), uint8(V[1] * 255.f + 0.5f),
				           uint8(V[2] * 255.f + 0.5f), uint8(V[3] * 255.f + 0.5f));
				return true;
			}
			return false;
		}
		if (const FLinearColorProperty* LinearColorProperty = CastField<FLinearColorProperty>(&Property))
		{
			return ImGui::ColorEdit4(Label, LinearColorProperty->GetPropertyValue(ValuePtr).RGBA);
		}

        if (const auto* NameProperty = CastField<FNameProperty>(&Property))
        {
            auto& Value = NameProperty->GetPropertyValue(ValuePtr);
            char Buffer[256] = {}; strncpy_s(Buffer, Value.ToString().c_str(), sizeof(Buffer)-1);
            if (ImGui::InputText(Label,Buffer,sizeof(Buffer))) { Value = FName(Buffer); return true; }
            return false;
        }
		if (const FStrProperty* StrProperty = CastField<FStrProperty>(&Property))
		{
			FString& Value = StrProperty->GetPropertyValue(ValuePtr);

			char Buffer[256] = {};
			strncpy_s(Buffer, Value.c_str(), sizeof(Buffer) - 1);
			if (CustomFont)
				ImGui::PushFont(CustomFont);
			const bool bChanged = ImGui::InputText(Label, Buffer, sizeof(Buffer));
			if (bChanged)
				Value = Buffer;
			if (CustomFont)
				ImGui::PopFont();
			return bChanged;
		}
		if (const FTransformProperty* TransformProperty = CastField<FTransformProperty>(&Property))
		{
			FTransform& Value = TransformProperty->GetPropertyValue(ValuePtr);
			ImGui::PushID(ValuePtr);

			bool bChanged = false;
			bChanged |= DrawVector3Controller("Location", Value.Location.V, 0.0f, 55.0f);
			// 드래그 중 값이 튀지 않도록 프로퍼티마다 마지막 오일러 값을 기억한다
			static TMap<const void*, FRotationConversionCache> RotationCaches;
			FRotationConversionCache& RotationCache = RotationCaches[ValuePtr];
			FRotator Euler = RotationCache.QuatToRotator(Value.Rotation);
			if (DrawRotatorAsXYZ("Rotation", Euler))
			{
				Value.Rotation = RotationCache.RotatorToQuat(Euler);
				bChanged = true;
			}
			bChanged |= DrawVector3Controller("Scale", Value.Scale.V, 1.0f, 55.0f);
			ImGui::PopID();
			return bChanged;
		}
		if (const FClassProperty* ClassProperty = CastField<FClassProperty>(&Property))
		{
			TArray<void*> ValuePtrs;
			ValuePtrs.Add(ValuePtr);
			return DrawClassPicker(Label, *ClassProperty, ValuePtrs);
		}
		if (const FObjectProperty* ObjectProperty = CastField<FObjectProperty>(&Property))
		{
			UObject** ObjPtr = &ObjectProperty->GetPropertyValue(ValuePtr);
			const UClass* PropertyClass = ObjectProperty->PropertyClass;


            if (PropertyClass == UPhysicalMaterial::StaticClass())
            {
                auto** Material = reinterpret_cast<UPhysicalMaterial**>(ObjPtr);
                return DrawPhysicalMaterialPicker(*Material, false, "##PhysicalMaterial", [&](UPhysicalMaterial* Picked){ *Material = Picked; });
            }
			if (PropertyClass == UMaterial::StaticClass())
			{
				UMaterial** MaterialPtr = reinterpret_cast<UMaterial**>(ObjPtr);
				return DrawMaterialAssetSlot(*MaterialPtr, Label,
				                             [MaterialPtr](UMaterial* Picked)
				                             { *MaterialPtr = Picked; });
			}
			else if (PropertyClass == UFont::StaticClass())
			{
				DrawFontSlot(Object, reinterpret_cast<UFont**>(ObjPtr));
			}
			else if (PropertyClass == UStaticMesh::StaticClass())
			{
				DrawMeshSlot(Object, reinterpret_cast<UStaticMesh**>(ObjPtr));
			}
			else if (PropertyClass == UParticleSystem::StaticClass())
			{
				return DrawParticleSystemSlot(Object, reinterpret_cast<UParticleSystem**>(ObjPtr));
			}
			else if (PropertyClass == UTexture2D::StaticClass())
			{
				UTexture2D** TexturePtr = reinterpret_cast<UTexture2D**>(ObjPtr);
				return DrawTexturePicker(*TexturePtr, Label,
				                         [TexturePtr](UTexture2D* Picked)
				                         { *TexturePtr = Picked; });
			}
			return false;
		}

		if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(&Property))
		{
			// TArray<T>: 원소 개수와 +/- 버튼을 한 줄에 그리고, 원소를 한 줄(구조체는 접는 트리)씩 그린다.
			// 원소 추가는 기본값으로 만들고, -는 마지막 원소를 지운다.
			if (!ArrayProperty->Inner || !ArrayProperty->GetNumFn || !ArrayProperty->SetNumFn || !ArrayProperty->GetDataFn)
			{
				ImGui::TextDisabled("(Invalid array)");
				return false;
			}
			bool bChanged = false;
			ImGui::PushID(Label);
			ImGui::AlignTextToFramePadding();
			ImGui::Text("%d elements", ArrayProperty->Num(ValuePtr));
			ImGui::SameLine();
			if (ImGui::SmallButton("+"))
			{
				ArrayProperty->SetNumFn(ValuePtr, ArrayProperty->Num(ValuePtr) + 1);
				bChanged = true;
			}
			ImGui::SameLine();
			ImGui::BeginDisabled(ArrayProperty->Num(ValuePtr) == 0);
			if (ImGui::SmallButton("-"))
			{
				ArrayProperty->SetNumFn(ValuePtr, ArrayProperty->Num(ValuePtr) - 1);
				bChanged = true;
			}
			ImGui::EndDisabled();

			const bool bStructElement = ArrayProperty->Inner->IsA<FStructProperty>();
			const int32 Count = ArrayProperty->Num(ValuePtr);
			for (int32 Index = 0; Index < Count; ++Index)
			{
				ImGui::PushID(Index);
				void* Element = ArrayProperty->GetElementPtr(ValuePtr, Index);
				char ElementName[16];
				snprintf(ElementName, sizeof(ElementName), "[%d]", Index);
				if (GPropertyGridDepth > 0)
				{
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					if (bStructElement)
					{
						const bool bOpen = DrawPropertyGridTreeLabel(ElementName);
						ImGui::TableSetColumnIndex(1);
						if (bOpen)
						{
							++GStructIndentLevel;
							bChanged |= DrawPropertyValue(Object, *ArrayProperty->Inner, Element, "##Element", CustomFont);
							--GStructIndentLevel;
						}
					}
					else
					{
						DrawPropertyGridLabel(ElementName);
						ImGui::TableSetColumnIndex(1);
						ImGui::SetNextItemWidth(-1.0f);
						bChanged |= DrawPropertyValue(Object, *ArrayProperty->Inner, Element, "##Element", CustomFont);
					}
				}
				else
				{
					// 테이블 바깥 폴백: 이름 한 줄 아래에 값을 그린다.
					ImGui::TextUnformatted(ElementName);
					ImGui::SetNextItemWidth(-1.0f);
					bChanged |= DrawPropertyValue(Object, *ArrayProperty->Inner, Element, "##Element", CustomFont);
				}
				ImGui::PopID();
			}
			ImGui::PopID();
			return bChanged;
		}

		if (const FStructProperty* StructProperty = CastField<FStructProperty>(&Property))
		{
			// USTRUCT: 구조체의 프로퍼티를 한 단계 들여 그린다. 컨테이너가 객체가 아니라 이 멤버의 주소다.
			const bool bUsePlainIndent = (GPropertyGridDepth == 0);
			if (bUsePlainIndent)
			{
				ImGui::Indent();
			}
			ImGui::PushID(Label);

			if (const FPropertyEditor::FStructDrawer* Drawer = GetStructDrawers().Find(StructProperty->Struct))
			{
				const bool bCustomChanged = (*Drawer)(Object, ValuePtr, *StructProperty->Struct, StructProperty->Meta, CustomFont);
				ImGui::PopID();
				if (bUsePlainIndent)
				{
					ImGui::Unindent();
				}
				return bCustomChanged;
			}

			TArray<const UStruct*> StructChain;
			for (const UStruct* Struct = StructProperty->Struct; Struct; Struct = Struct->GetSuperStruct())
			{
				StructChain.Add(Struct);
			}

			bool bChanged = false;
			for (auto It = StructChain.rbegin(); It != StructChain.rend(); ++It)
			{
				for (const FProperty* Member : (*It)->GetProperties())
				{
					if (!Member->HasAnyFlags(CPF_Edit))
					{
						continue;
					}
					const bool bReadOnly = Member->HasAnyFlags(CPF_EditConst);
					if (bReadOnly)
						ImGui::BeginDisabled();
					bChanged |= DrawPropertyRow(Object, ValuePtr, *Member, CustomFont);
					if (bReadOnly)
						ImGui::EndDisabled();
				}
			}

			ImGui::PopID();
			if (bUsePlainIndent)
			{
				ImGui::Unindent();
			}
			return bChanged;
		}

		ImGui::TextDisabled("(Unsupported %s)", Property.GetClass()->GetName());
		return false;
	}

	bool ShouldShowEditorProperty(UObject* Object, const FProperty& Property)
	{
		if (!Property.HasAnyFlags(CPF_Edit)) return false;
		if (auto* Component = Cast<USceneComponent>(Object); Component && !Component->CanEditTransform())
			return Property.Name != "Mobility";
		return true;
	}

	bool IsEditorPropertyReadOnly(UObject* Object, const FProperty& Property)
	{
		if (Property.HasAnyFlags(CPF_EditConst)) return true;
		const auto* Component = Cast<USceneComponent>(Object);
		return Property.Name == "Transform" && Component && !Component->CanEditTransform();
	}

	bool ShouldShowEditorProperty(const TArray<UObject*>& Objects, const FProperty& Property)
	{
		for (auto* Object : Objects)
			if (!ShouldShowEditorProperty(Object, Property)) return false;
		return !Objects.IsEmpty();
	}

	// 프로퍼티 한 줄: 라벨과 값 위젯. 값이 바뀌면 true
	// Container는 프로퍼티를 가진 메모리 (UObject 멤버면 객체, USTRUCT 멤버면 그 구조체 값)
	bool DrawPropertyRow(UObject* Object, void* Container, const FProperty& Property, ImFont* CustomFont,
	                     const FPropertyMeta* MetaOverride, const char* DisplayLabel)
	{
		if (Container == Object && !ShouldShowEditorProperty(Object, Property))
			return false;
		void* ValuePtr = Property.ContainerPtrToValuePtr(Container);
		const FString Label = "##" + Property.Name;
		const char* DisplayName = DisplayLabel ? DisplayLabel : Property.Name.c_str();

		if (GPropertyGridDepth > 0)
		{
			if (Property.IsA<FTransformProperty>())
			{
				if (Property.Name != "Transform" || GStructIndentLevel > 0)
				{
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					DrawPropertyGridLabel(DisplayName);
					ImGui::TableSetColumnIndex(1);
					++GStructIndentLevel;
					const bool bChanged = DrawPropertyValue(Object, Property, ValuePtr, Label.c_str(), CustomFont, MetaOverride);
					--GStructIndentLevel;
					return bChanged;
				}
				return DrawPropertyValue(Object, Property, ValuePtr, Label.c_str(), CustomFont, MetaOverride);
			}

			if (Property.IsA<FStructProperty>() || Property.IsA<FArrayProperty>())
			{
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				const bool bOpen = DrawPropertyGridTreeLabel(DisplayName);
				ImGui::TableSetColumnIndex(1);
				if (!bOpen)
				{
					return false;
				}
				++GStructIndentLevel;
				const bool bChanged = DrawPropertyValue(Object, Property, ValuePtr, Label.c_str(), CustomFont, MetaOverride);
				--GStructIndentLevel;
				return bChanged;
			}

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			DrawPropertyGridLabel(DisplayName);
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-1.0f);
			return DrawPropertyValue(Object, Property, ValuePtr, Label.c_str(), CustomFont, MetaOverride);
		}

		// 테이블 바깥에서 단일 호출될 때의 폴백 레이아웃
		const float StartX = ImGui::GetCursorPosX();
		const float AvailableWidth = ImGui::GetContentRegionAvail().x;
		const float LabelWidth = AvailableWidth * GDetailsNameColumnRatio;

		const bool bInline = !Property.IsA<FTransformProperty>() && !Property.IsA<FStructProperty>() && !Property.IsA<FArrayProperty>() && AvailableWidth >= EditorStyle::Scale(260.0f) && ImGui::CalcTextSize(DisplayName).x < LabelWidth;

		ImGui::AlignTextToFramePadding();
		ImGui::TextWrapped("%s", DisplayName);

		if (bInline)
		{
			ImGui::SameLine();
			ImGui::SetCursorPosX(StartX + LabelWidth);
		}

		ImGui::SetNextItemWidth(-1.0f);

		return DrawPropertyValue(Object, Property, ValuePtr, Label.c_str(), CustomFont, MetaOverride);
	}

	// UClass에 등록된 프로퍼티 한 줄. 구조체 멤버 하나가 바뀌어도 객체에는 바깥 프로퍼티(구조체)가 바뀌었다고 알린다.
	// (UE는 FPropertyChangedEvent에 MemberProperty와 안쪽 Property를 따로 담는다)
	bool DrawProperty(UObject* Object, const FProperty& Property, ImFont* CustomFont)
	{
		if (!DrawPropertyRow(Object, Object, Property, CustomFont))
		{
			return false;
		}

		Object->PostEditChangeProperty(Property);
		return true;
	}

	// 클래스 계층을 따라 올라가며 각 단계의 프로퍼티를 표시
	bool DrawProperties(UObject* Object, ImFont* CustomFont)
	{
		if (!Object)
		{
			return false;
		}

		bool bChanged = false;

		TArray<UClass*> ClassChain;
		for (UClass* Class = Object->GetClass(); Class; Class = Class->Super)
		{
			ClassChain.Add(Class);
		}

		// 기반 클래스부터 표시
		for (auto It = ClassChain.rbegin(); It != ClassChain.rend(); ++It)
		{
			UClass* Class = *It;

			// 노출할 프로퍼티가 하나도 없으면 헤더도 그리지 않는다
			bool bHasVisibleProperty = false;
			for (const FProperty* Property : Class->GetProperties())
			{
				if (ShouldShowEditorProperty(Object, *Property))
				{
					bHasVisibleProperty = true;
					break;
				}
			}
			if (!bHasVisibleProperty)
			{
				continue;
			}

			ImGui::PushID(Class->Name.c_str());
			if (ImGui::CollapsingHeader(Class->Name.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
			{
				if (BeginPropertyGridTable("CategoryProperties"))
				{
					for (const FProperty* Property : Class->GetProperties())
					{
						if (!ShouldShowEditorProperty(Object, *Property))
						{
							continue;
						}

						const bool bReadOnly = IsEditorPropertyReadOnly(Object, *Property);
						if (bReadOnly)
							ImGui::BeginDisabled();
						bChanged |= DrawProperty(Object, *Property, CustomFont);
						if (bReadOnly)
							ImGui::EndDisabled();
					}
					EndPropertyGridTable();
				}
			}
			ImGui::PopID();
		}

		return bChanged;
	}

	// ---- 다중 선택 공통 프로퍼티 편집 도우미 ----
	TArray<UClass*> GetCommonClassChain(const TArray<UObject*>& Objects)
	{
		TArray<UClass*> Common;
		if (Objects.IsEmpty() || !Objects[0])
		{
			return Common;
		}

		auto BuildChain = [](UClass* Leaf) -> TArray<UClass*>
		{
			TArray<UClass*> Temp;
			for (UClass* C = Leaf; C; C = C->Super)
			{
				Temp.Add(C);
			}
			TArray<UClass*> Result;
			for (auto It = Temp.rbegin(); It != Temp.rend(); ++It)
			{
				Result.Add(*It);
			}
			return Result;
		};

		Common = BuildChain(Objects[0]->GetClass());
		for (int32 i = 1; i < Objects.Num(); ++i)
		{
			if (!Objects[i])
			{
				Common.Empty();
				return Common;
			}
			const TArray<UClass*> Chain = BuildChain(Objects[i]->GetClass());
			int32 MatchLen = 0;
			const int32 Limit = (std::min)(Common.Num(), Chain.Num());
			while (MatchLen < Limit && Common[MatchLen] == Chain[MatchLen])
			{
				++MatchLen;
			}
			while (Common.Num() > MatchLen)
			{
				Common.RemoveAt(Common.Num() - 1);
			}
		}
		return Common;
	}

	bool DrawMultiPropertyValue(
	    const TArray<UObject*>& Objects,
	    const TArray<void*>& ValuePtrs,
	    const FProperty& Property,
	    const char* Label,
	    ImFont* CustomFont)
	{
		if (Objects.IsEmpty() || ValuePtrs.Num() != Objects.Num())
		{
			return false;
		}
		constexpr float FloatEps = 1e-4f;

		if (const FFloatProperty* FloatProp = CastField<FFloatProperty>(&Property))
		{
			const float First = FloatProp->GetPropertyValue(ValuePtrs[0]);
			bool bMixed = false;
			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				if (std::abs(FloatProp->GetPropertyValue(ValuePtrs[i]) - First) > FloatEps)
				{
					bMixed = true;
					break;
				}
			}
			float Val = First;
			const FDragSettings Drag = GetDragSettings(FloatProp->Meta, 0.1f);
			if (ImGui::DragFloat(Label, &Val, Drag.Speed, Drag.Min, Drag.Max, bMixed ? "Multiple Values" : "%.3f"))
			{
				ClampToMeta(&Val, 1, FloatProp->Meta);
				for (void* Ptr : ValuePtrs)
				{
					FloatProp->GetPropertyValue(Ptr) = Val;
				}
				return true;
			}
			return false;
		}

		if (const FIntProperty* IntProp = CastField<FIntProperty>(&Property))
		{
			const int32 First = IntProp->GetPropertyValue(ValuePtrs[0]);
			bool bMixed = false;
			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				if (IntProp->GetPropertyValue(ValuePtrs[i]) != First)
				{
					bMixed = true;
					break;
				}
			}
			int32 Val = First;
			const FPropertyMeta& Meta = IntProp->Meta;
			const FDragSettings Drag = GetDragSettings(Meta, 1.0f);
			if (ImGui::DragInt(Label, &Val, Drag.Speed, ToIntBound(Drag.Min), ToIntBound(Drag.Max), bMixed ? "Multiple Values" : "%d"))
			{
				if (Meta.HasClamp())
				{
					Val = ToIntBound(std::clamp(static_cast<float>(Val), Meta.ClampMin, Meta.ClampMax));
				}
				for (void* Ptr : ValuePtrs)
				{
					IntProp->GetPropertyValue(Ptr) = Val;
				}
				return true;
			}
			return false;
		}

		if (const FUInt32Property* UIntProp = CastField<FUInt32Property>(&Property))
		{
			const uint32 First = UIntProp->GetPropertyValue(ValuePtrs[0]);
			bool bMixed = false;
			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				if (UIntProp->GetPropertyValue(ValuePtrs[i]) != First)
				{
					bMixed = true;
					break;
				}
			}
			uint32 Val = First;
			const FPropertyMeta& Meta = UIntProp->Meta;
			const FDragSettings Drag = GetDragSettings(Meta, 1.0f);
			const uint32 Min = ToUIntBound(Drag.Min);
			const uint32 Max = Drag.Min < Drag.Max ? ToUIntBound(Drag.Max) : UINT_MAX;
			if (ImGui::DragScalar(Label, ImGuiDataType_U32, &Val, Drag.Speed, &Min, &Max, bMixed ? "Multiple Values" : "%u"))
			{
				if (Meta.HasClamp())
				{
					Val = ToUIntBound(std::clamp(static_cast<float>(Val), Meta.ClampMin, Meta.ClampMax));
				}
				for (void* Ptr : ValuePtrs)
				{
					UIntProp->GetPropertyValue(Ptr) = Val;
				}
				return true;
			}
			return false;
		}

		if (const FBoolProperty* BoolProp = CastField<FBoolProperty>(&Property))
		{
			bool bAllTrue = true;
			bool bAllFalse = true;
			for (void* Ptr : ValuePtrs)
			{
				const bool V = BoolProp->GetPropertyValue(Ptr);
				bAllTrue &= V;
				bAllFalse &= !V;
			}
			const bool bMixed = !(bAllTrue || bAllFalse);
			bool DisplayVal = bAllTrue;
			ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, bMixed);
			const bool bClicked = ImGui::Checkbox(Label, &DisplayVal);
			ImGui::PopItemFlag();
			if (bClicked)
			{
				const bool NewVal = !bAllTrue;
				for (void* Ptr : ValuePtrs)
				{
					BoolProp->GetPropertyValue(Ptr) = NewVal;
				}
				return true;
			}
			return false;
		}

		if (const FEnumProperty* EnumProp = CastField<FEnumProperty>(&Property))
		{
			const FEnumInfo* EnumInfo = EnumProp->Enum;
			if (!EnumInfo)
			{
				ImGui::TextDisabled("(No enum info)");
				return false;
			}
			const int64 First = EnumProp->GetValue(ValuePtrs[0]);
			bool bMixed = false;
			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				if (EnumProp->GetValue(ValuePtrs[i]) != First)
				{
					bMixed = true;
					break;
				}
			}
			bool bChanged = false;
			const FString Preview = bMixed ? "Multiple Values" : EnumInfo->ToName(First);
			if (ImGui::BeginCombo(Label, Preview.c_str()))
			{
				for (const FEnumEntry& Entry : EnumInfo->Entries)
				{
					if (Entry.bHidden)
						continue;
					const bool bSelected = !bMixed && Entry.Value == First;
					if (ImGui::Selectable(Entry.Name.c_str(), bSelected) && (bMixed || !bSelected))
					{
						for (void* Ptr : ValuePtrs)
						{
							EnumProp->SetValue(Ptr, Entry.Value);
						}
						bChanged = true;
					}
					if (bSelected)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}
			return bChanged;
		}

		if (const FVectorProperty* VecProp = CastField<FVectorProperty>(&Property))
		{
			const FVector& First = VecProp->GetPropertyValue(ValuePtrs[0]);
			float Vals[3] = {First.X, First.Y, First.Z};
			bool Mixed[3] = {false, false, false};
			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				const FVector& V = VecProp->GetPropertyValue(ValuePtrs[i]);
				if (std::abs(V.X - First.X) > FloatEps)
					Mixed[0] = true;
				if (std::abs(V.Y - First.Y) > FloatEps)
					Mixed[1] = true;
				if (std::abs(V.Z - First.Z) > FloatEps)
					Mixed[2] = true;
			}
			bool AxisChanged[3] = {};
			if (DrawMultiVector3Controller(Property.Name, Vals, Mixed, AxisChanged, 0.0f, 55.0f))
			{
				for (void* Ptr : ValuePtrs)
				{
					FVector& V = VecProp->GetPropertyValue(Ptr);
					if (AxisChanged[0])
						V.X = Vals[0];
					if (AxisChanged[1])
						V.Y = Vals[1];
					if (AxisChanged[2])
						V.Z = Vals[2];
					ClampToMeta(V.V, 3, VecProp->Meta);
				}
				return true;
			}
			return false;
		}

		if (const FRotatorProperty* RotProp = CastField<FRotatorProperty>(&Property))
		{
			const FRotator& First = RotProp->GetPropertyValue(ValuePtrs[0]);
			float Vals[3] = {First.Roll, First.Pitch, First.Yaw};
			bool Mixed[3] = {false, false, false};
			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				const FRotator& R = RotProp->GetPropertyValue(ValuePtrs[i]);
				if (std::abs(R.Roll - First.Roll) > FloatEps)
					Mixed[0] = true;
				if (std::abs(R.Pitch - First.Pitch) > FloatEps)
					Mixed[1] = true;
				if (std::abs(R.Yaw - First.Yaw) > FloatEps)
					Mixed[2] = true;
			}
			bool AxisChanged[3] = {};
			if (DrawMultiVector3Controller(Property.Name, Vals, Mixed, AxisChanged, 0.0f, 55.0f))
			{
				ClampToMeta(Vals, 3, RotProp->Meta);
				for (void* Ptr : ValuePtrs)
				{
					FRotator& R = RotProp->GetPropertyValue(Ptr);
					if (AxisChanged[0])
						R.Roll = Vals[0];
					if (AxisChanged[1])
						R.Pitch = Vals[1];
					if (AxisChanged[2])
						R.Yaw = Vals[2];
				}
				return true;
			}
			return false;
		}

		if (const FVector4Property* Vec4Prop = CastField<FVector4Property>(&Property))
		{
			const FVector4& First = Vec4Prop->GetPropertyValue(ValuePtrs[0]);
			bool bMixed = false;
			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				const FVector4& V = Vec4Prop->GetPropertyValue(ValuePtrs[i]);
				if (std::abs(V.X - First.X) > FloatEps || std::abs(V.Y - First.Y) > FloatEps ||
				    std::abs(V.Z - First.Z) > FloatEps || std::abs(V.W - First.W) > FloatEps)
				{
					bMixed = true;
					break;
				}
			}
			FVector4 Val = First;
			const FDragSettings Drag = GetDragSettings(Vec4Prop->Meta, 0.1f);
			if (ImGui::DragFloat4(Label, &Val.X, Drag.Speed, Drag.Min, Drag.Max, bMixed ? "Multiple Values" : "%.3f"))
			{
				ClampToMeta(&Val.X, 4, Vec4Prop->Meta);
				for (void* Ptr : ValuePtrs)
				{
					Vec4Prop->GetPropertyValue(Ptr) = Val;
				}
				return true;
			}
			return false;
		}

		if (const FColorProperty* ColorProp = CastField<FColorProperty>(&Property))
		{
			const FColor& First = ColorProp->GetPropertyValue(ValuePtrs[0]);
			bool bMixed = false;
			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				const FColor& C = ColorProp->GetPropertyValue(ValuePtrs[i]);
				if (C.R != First.R || C.G != First.G || C.B != First.B || C.A != First.A)
				{
					bMixed = true;
					break;
				}
			}
			float V[4] = {First.R / 255.f, First.G / 255.f, First.B / 255.f, First.A / 255.f};
			const bool bChanged = ImGui::ColorEdit4(Label, V);
			if (bMixed)
				ImGui::TextDisabled("(Multiple Values)");
			if (bChanged)
			{
				const FColor NewC(
				    uint8(V[0] * 255.f + 0.5f), uint8(V[1] * 255.f + 0.5f),
				    uint8(V[2] * 255.f + 0.5f), uint8(V[3] * 255.f + 0.5f));
				for (void* Ptr : ValuePtrs)
				{
					ColorProp->GetPropertyValue(Ptr) = NewC;
				}
				return true;
			}
			return false;
		}

		if (const FLinearColorProperty* LinColorProp = CastField<FLinearColorProperty>(&Property))
		{
			const FLinearColor& First = LinColorProp->GetPropertyValue(ValuePtrs[0]);
			bool bMixed = false;
			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				const FLinearColor& C = LinColorProp->GetPropertyValue(ValuePtrs[i]);
				if (std::abs(C.RGBA[0] - First.RGBA[0]) > FloatEps || std::abs(C.RGBA[1] - First.RGBA[1]) > FloatEps ||
				    std::abs(C.RGBA[2] - First.RGBA[2]) > FloatEps || std::abs(C.RGBA[3] - First.RGBA[3]) > FloatEps)
				{
					bMixed = true;
					break;
				}
			}
			FLinearColor Val = First;
			const bool bChanged = ImGui::ColorEdit4(Label, Val.RGBA);
			if (bMixed)
				ImGui::TextDisabled("(Multiple Values)");
			if (bChanged)
			{
				for (void* Ptr : ValuePtrs)
				{
					LinColorProp->GetPropertyValue(Ptr) = Val;
				}
				return true;
			}
			return false;
		}

		if (const FStrProperty* StrProp = CastField<FStrProperty>(&Property))
		{
			const FString& First = StrProp->GetPropertyValue(ValuePtrs[0]);
			bool bMixed = false;
			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				if (StrProp->GetPropertyValue(ValuePtrs[i]) != First)
				{
					bMixed = true;
					break;
				}
			}
			char Buffer[256] = {};
			if (!bMixed)
			{
				strncpy_s(Buffer, First.c_str(), sizeof(Buffer) - 1);
			}
			if (CustomFont)
				ImGui::PushFont(CustomFont);
			const ImGuiInputTextFlags TextFlags = bMixed ? ImGuiInputTextFlags_EnterReturnsTrue : ImGuiInputTextFlags_None;
			const bool bChanged = ImGui::InputTextWithHint(Label, bMixed ? "Multiple Values (Enter)" : "", Buffer, sizeof(Buffer), TextFlags);
			if (CustomFont)
				ImGui::PopFont();
			if (bChanged)
			{
				const FString NewStr(Buffer);
				for (void* Ptr : ValuePtrs)
				{
					StrProp->GetPropertyValue(Ptr) = NewStr;
				}
				return true;
			}
			return false;
		}

		if (const FTransformProperty* TransformProp = CastField<FTransformProperty>(&Property))
		{
			static TMap<const void*, FRotationConversionCache> MultiRotationCaches;
			const FTransform& First = TransformProp->GetPropertyValue(ValuePtrs[0]);
			const FRotator FirstRot = MultiRotationCaches[ValuePtrs[0]].QuatToRotator(First.Rotation);

			float Loc[3] = {First.Location.X, First.Location.Y, First.Location.Z};
			float Rot[3] = {FirstRot.Roll, FirstRot.Pitch, FirstRot.Yaw};
			float Scale[3] = {First.Scale.X, First.Scale.Y, First.Scale.Z};
			bool LocMixed[3] = {false, false, false};
			bool RotMixed[3] = {false, false, false};
			bool ScaleMixed[3] = {false, false, false};

			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				const FTransform& T = TransformProp->GetPropertyValue(ValuePtrs[i]);
				const FRotator R = MultiRotationCaches[ValuePtrs[i]].QuatToRotator(T.Rotation);
				if (std::abs(T.Location.X - First.Location.X) > FloatEps)
					LocMixed[0] = true;
				if (std::abs(T.Location.Y - First.Location.Y) > FloatEps)
					LocMixed[1] = true;
				if (std::abs(T.Location.Z - First.Location.Z) > FloatEps)
					LocMixed[2] = true;

				if (std::abs(R.Roll - FirstRot.Roll) > FloatEps)
					RotMixed[0] = true;
				if (std::abs(R.Pitch - FirstRot.Pitch) > FloatEps)
					RotMixed[1] = true;
				if (std::abs(R.Yaw - FirstRot.Yaw) > FloatEps)
					RotMixed[2] = true;

				if (std::abs(T.Scale.X - First.Scale.X) > FloatEps)
					ScaleMixed[0] = true;
				if (std::abs(T.Scale.Y - First.Scale.Y) > FloatEps)
					ScaleMixed[1] = true;
				if (std::abs(T.Scale.Z - First.Scale.Z) > FloatEps)
					ScaleMixed[2] = true;
			}

			ImGui::PushID(Property.Name.c_str());
			bool bChanged = false;
			bool LocChanged[3] = {};
			if (DrawMultiVector3Controller("Location", Loc, LocMixed, LocChanged, 0.0f, 55.0f))
			{
				for (void* Ptr : ValuePtrs)
				{
					FTransform& T = TransformProp->GetPropertyValue(Ptr);
					if (LocChanged[0])
						T.Location.X = Loc[0];
					if (LocChanged[1])
						T.Location.Y = Loc[1];
					if (LocChanged[2])
						T.Location.Z = Loc[2];
				}
				bChanged = true;
			}

			bool RotChanged[3] = {};
			if (DrawMultiVector3Controller("Rotation", Rot, RotMixed, RotChanged, 0.0f, 55.0f))
			{
				for (void* Ptr : ValuePtrs)
				{
					FTransform& T = TransformProp->GetPropertyValue(Ptr);
					FRotationConversionCache& Cache = MultiRotationCaches[Ptr];
					FRotator Euler = Cache.QuatToRotator(T.Rotation);
					if (RotChanged[0])
						Euler.Roll = Rot[0];
					if (RotChanged[1])
						Euler.Pitch = Rot[1];
					if (RotChanged[2])
						Euler.Yaw = Rot[2];
					T.Rotation = Cache.RotatorToQuat(Euler);
				}
				bChanged = true;
			}

			bool ScaleChanged[3] = {};
			if (DrawMultiVector3Controller("Scale", Scale, ScaleMixed, ScaleChanged, 1.0f, 55.0f))
			{
				for (void* Ptr : ValuePtrs)
				{
					FTransform& T = TransformProp->GetPropertyValue(Ptr);
					if (ScaleChanged[0])
						T.Scale.X = Scale[0];
					if (ScaleChanged[1])
						T.Scale.Y = Scale[1];
					if (ScaleChanged[2])
						T.Scale.Z = Scale[2];
				}
				bChanged = true;
			}
			ImGui::PopID();
			return bChanged;
		}

		if (const FClassProperty* ClassProp = CastField<FClassProperty>(&Property))
			return DrawClassPicker(Label, *ClassProp, ValuePtrs);

		if (const FObjectProperty* ObjectProp = CastField<FObjectProperty>(&Property))
		{
			UObject* First = ObjectProp->GetPropertyValue(ValuePtrs[0]);
			bool bMixed = false;
			for (int32 i = 1; i < ValuePtrs.Num(); ++i)
			{
				if (ObjectProp->GetPropertyValue(ValuePtrs[i]) != First)
				{
					bMixed = true;
					break;
				}
			}
			const UClass* PropertyClass = ObjectProp->PropertyClass;
			if (PropertyClass == UStaticMesh::StaticClass())
			{
				UStaticMesh* Current = bMixed ? nullptr : Cast<UStaticMesh>(First);
				const FString CurrentPath = Current ? Current->GetPath() : "";
				const FString Preview = bMixed ? "Multiple Values" : (Current ? GetAssetDisplayName(CurrentPath) : "None");
				ImGui::SetNextItemWidth(-1.0f);
				bool bPicked = false;
				if (ImGui::BeginCombo("##MultiStaticMesh", Preview.c_str()))
				{
					auto ApplyMesh = [&](UStaticMesh* NewMesh)
					{
						for (int32 i = 0; i < Objects.Num(); ++i)
						{
							if (UStaticMeshComponent* MeshComp = Cast<UStaticMeshComponent>(Objects[i]))
								MeshComp->SetStaticMesh(NewMesh);
							else
								ObjectProp->GetPropertyValue(ValuePtrs[i]) = NewMesh;
						}
						bPicked = true;
					};
					if (ImGui::Selectable("None", !bMixed && Current == nullptr) && (bMixed || Current != nullptr))
					{
						ApplyMesh(nullptr);
					}
					for (TObjectIterator<UStaticMesh> Itr; Itr; ++Itr)
					{
						const bool bSelected = !bMixed && (*Itr == Current);
						const FString ItemPath = Itr->GetPath();
						ImGui::PushID(*Itr);
						if (ImGui::Selectable(GetAssetDisplayName(ItemPath).c_str(), bSelected))
						{
							ApplyMesh(*Itr);
						}
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("%s", ItemPath.c_str());
						ImGui::PopID();
					}
					for (const FString& ItemPath : UAssetManager::GetUnloadedAssetPaths(EAssetType::StaticMesh))
					{
						ImGui::PushID(ItemPath.c_str());
						if (ImGui::Selectable(GetAssetDisplayName(ItemPath).c_str(), false))
						{
							if (UStaticMesh* Mesh = UAssetManager::GetAssetByPath<UStaticMesh>(ItemPath))
								ApplyMesh(Mesh);
						}
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("%s", ItemPath.c_str());
						ImGui::PopID();
					}
					ImGui::EndCombo();
				}
				return bPicked;
			}
			else if (PropertyClass == UFont::StaticClass())
			{
				UFont* Current = bMixed ? nullptr : Cast<UFont>(First);
				const FString Preview = bMixed ? "Multiple Values" : (Current ? GetAssetDisplayName(Current->GetPath()) : "None");
				ImGui::SetNextItemWidth(-1.0f);
				bool bPicked = false;
				if (ImGui::BeginCombo("##MultiFont", Preview.c_str()))
				{
					auto ApplyFont = [&](UFont* NewFont)
					{
						for (int32 i = 0; i < Objects.Num(); ++i)
						{
							if (UTextRenderComponent* TextComp = Cast<UTextRenderComponent>(Objects[i]))
								TextComp->SetFont(NewFont);
							else
								ObjectProp->GetPropertyValue(ValuePtrs[i]) = NewFont;
						}
						bPicked = true;
					};
					for (TObjectIterator<UFont> Itr; Itr; ++Itr)
					{
						const bool bSelected = !bMixed && (*Itr == Current);
						const FString ItemPath = Itr->GetPath();
						ImGui::PushID(*Itr);
						if (ImGui::Selectable(GetAssetDisplayName(ItemPath).c_str(), bSelected))
							ApplyFont(*Itr);
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("%s", ItemPath.c_str());
						ImGui::PopID();
					}
					for (const FString& ItemPath : UAssetManager::GetUnloadedAssetPaths(EAssetType::Font))
					{
						ImGui::PushID(ItemPath.c_str());
						if (ImGui::Selectable(GetAssetDisplayName(ItemPath).c_str(), false))
						{
							if (UFont* Font = UAssetManager::GetAssetByPath<UFont>(ItemPath))
								ApplyFont(Font);
						}
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("%s", ItemPath.c_str());
						ImGui::PopID();
					}
					ImGui::EndCombo();
				}
				return bPicked;
			}
			else if (PropertyClass == UParticleSystem::StaticClass())
			{
				return DrawParticleSystemPicker(Cast<UParticleSystem>(First), bMixed, "##MultiParticleSystem",
				                                [&](UParticleSystem* Picked)
				                                {
					                                for (int32 i = 0; i < Objects.Num(); ++i)
					                                {
						                                ApplyParticleTemplate(Objects[i],
						                                                      reinterpret_cast<UParticleSystem**>(&ObjectProp->GetPropertyValue(ValuePtrs[i])), Picked);
					                                }
				                                });
			}
			else if (PropertyClass == UTexture2D::StaticClass())
			{
				UTexture2D* Current = bMixed ? nullptr : Cast<UTexture2D>(First);
				return DrawTexturePicker(Current, Label,
				                         [&](UTexture2D* Picked)
				                         {
					                         for (void* Ptr : ValuePtrs)
					                         {
						                         ObjectProp->GetPropertyValue(Ptr) = Picked;
					                         }
				                         });
			}
			else
			{
				ImGui::TextDisabled(bMixed ? "Multiple Values" : "(Object)");
			}
			return false;
		}

		if (Property.IsA<FArrayProperty>())
		{
			// 배열 편집은 객체 하나를 골랐을 때만 한다. 여러 객체의 서로 다른 배열을 한꺼번에 고치지 않는다.
			if (Objects.Num() == 1)
				return DrawPropertyValue(Objects[0], Property, ValuePtrs[0], Label, CustomFont);
			ImGui::TextDisabled("(Select one object to edit)");
			return false;
		}

		if (const FStructProperty* StructProp = CastField<FStructProperty>(&Property))
		{
			const bool bUsePlainIndent = (GPropertyGridDepth == 0);
			if (bUsePlainIndent)
			{
				ImGui::Indent();
			}
			ImGui::PushID(Label);

			TArray<const UStruct*> StructChain;
			for (const UStruct* Struct = StructProp->Struct; Struct; Struct = Struct->GetSuperStruct())
			{
				StructChain.Add(Struct);
			}

			bool bChanged = false;
			for (auto It = StructChain.rbegin(); It != StructChain.rend(); ++It)
			{
				for (const FProperty* Member : (*It)->GetProperties())
				{
					if (!Member->HasAnyFlags(CPF_Edit))
						continue;
					const bool bReadOnly = Member->HasAnyFlags(CPF_EditConst);
					if (bReadOnly)
						ImGui::BeginDisabled();
					bChanged |= DrawMultiPropertyRow(Objects, ValuePtrs, *Member, CustomFont);
					if (bReadOnly)
						ImGui::EndDisabled();
				}
			}

			ImGui::PopID();
			if (bUsePlainIndent)
			{
				ImGui::Unindent();
			}
			return bChanged;
		}

		ImGui::TextDisabled("(Unsupported %s)", Property.GetClass()->GetName());
		return false;
	}

	bool DrawMultiPropertyRow(
	    const TArray<UObject*>& Objects,
	    const TArray<void*>& Containers,
	    const FProperty& Property,
	    ImFont* CustomFont)
	{
		for (int32 I = 0; I < Objects.Num(); ++I)
			if (Containers[I] == Objects[I] && !ShouldShowEditorProperty(Objects[I], Property))
				return false;
		TArray<void*> ValuePtrs;
		ValuePtrs.Reserve(Containers.Num());
		for (void* Container : Containers)
		{
			ValuePtrs.Add(Property.ContainerPtrToValuePtr(Container));
		}

		const FString Label = "##" + Property.Name;
		const char* DisplayName = Property.Name.c_str();
		const bool bUsesFullWidthController = Property.IsA<FVectorProperty>() || Property.IsA<FRotatorProperty>();

		if (GPropertyGridDepth > 0)
		{
			if (bUsesFullWidthController)
			{
				return DrawMultiPropertyValue(Objects, ValuePtrs, Property, Label.c_str(), CustomFont);
			}
			if (Property.IsA<FTransformProperty>())
			{
				if (Property.Name != "Transform" || GStructIndentLevel > 0)
				{
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					DrawPropertyGridLabel(DisplayName);
					ImGui::TableSetColumnIndex(1);
					++GStructIndentLevel;
					const bool bChanged = DrawMultiPropertyValue(Objects, ValuePtrs, Property, Label.c_str(), CustomFont);
					--GStructIndentLevel;
					return bChanged;
				}
				return DrawMultiPropertyValue(Objects, ValuePtrs, Property, Label.c_str(), CustomFont);
			}
			if (Property.IsA<FStructProperty>() || Property.IsA<FArrayProperty>())
			{
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				const bool bOpen = DrawPropertyGridTreeLabel(DisplayName);
				ImGui::TableSetColumnIndex(1);
				if (!bOpen)
				{
					return false;
				}
				++GStructIndentLevel;
				const bool bChanged = DrawMultiPropertyValue(Objects, ValuePtrs, Property, Label.c_str(), CustomFont);
				--GStructIndentLevel;
				return bChanged;
			}

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			DrawPropertyGridLabel(DisplayName);
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-1.0f);
			return DrawMultiPropertyValue(Objects, ValuePtrs, Property, Label.c_str(), CustomFont);
		}

		if (!bUsesFullWidthController)
		{
			const float StartX = ImGui::GetCursorPosX();
			const float AvailableWidth = ImGui::GetContentRegionAvail().x;
			const float LabelWidth = AvailableWidth * GDetailsNameColumnRatio;
			const bool bInline = !Property.IsA<FTransformProperty>() && !Property.IsA<FStructProperty>() && !Property.IsA<FArrayProperty>() && AvailableWidth >= EditorStyle::Scale(260.0f) && ImGui::CalcTextSize(DisplayName).x < LabelWidth;

			ImGui::AlignTextToFramePadding();
			ImGui::TextWrapped("%s", DisplayName);
			if (bInline)
			{
				ImGui::SameLine();
				ImGui::SetCursorPosX(StartX + LabelWidth);
			}
			ImGui::SetNextItemWidth(-1.0f);
		}

		return DrawMultiPropertyValue(Objects, ValuePtrs, Property, Label.c_str(), CustomFont);
	}

	void DrawMultiProperties(const TArray<UObject*>& Objects, ImFont* CustomFont)
	{
		if (Objects.IsEmpty())
		{
			return;
		}

		const TArray<UClass*> CommonChain = GetCommonClassChain(Objects);
		for (UClass* Class : CommonChain)
		{
			bool bHasVisibleProperty = false;
			for (const FProperty* Property : Class->GetProperties())
			{
				if (ShouldShowEditorProperty(Objects, *Property))
				{
					bHasVisibleProperty = true;
					break;
				}
			}
			if (!bHasVisibleProperty)
				continue;

			ImGui::PushID(Class->Name.c_str());
			if (ImGui::CollapsingHeader(Class->Name.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
			{
				if (BeginPropertyGridTable("MultiCategoryProperties"))
				{
					TArray<void*> Containers;
					Containers.Reserve(Objects.Num());
					for (UObject* Obj : Objects)
					{
						Containers.Add(Obj);
					}

					for (const FProperty* Property : Class->GetProperties())
					{
						if (!ShouldShowEditorProperty(Objects, *Property))
							continue;
						bool bReadOnly = false;
						for (auto* Object : Objects)
							bReadOnly |= IsEditorPropertyReadOnly(Object, *Property);
						if (bReadOnly)
							ImGui::BeginDisabled();
						if (DrawMultiPropertyRow(Objects, Containers, *Property, CustomFont))
						{
							for (UObject* Obj : Objects)
							{
								Obj->PostEditChangeProperty(*Property);
							}
						}
						if (bReadOnly)
							ImGui::EndDisabled();
					}
					EndPropertyGridTable();
				}
			}
			ImGui::PopID();
		}
	}
}

using namespace DetailsPrivate;

namespace FPropertyEditor
{
	void RegisterStructDrawer(const UScriptStruct* Struct, FStructDrawer Drawer)
	{
		if (Struct && Drawer)
		{
			GetStructDrawers().Add(Struct, Drawer);
		}
	}

	bool BeginPropertyGrid(const char* TableId)
	{
		return BeginPropertyGridTable(TableId);
	}

	void EndPropertyGrid()
	{
		EndPropertyGridTable();
	}

	void SetAssetSlotCallbacks(FAssetSlotCallbacks Callbacks)
	{
		GetAssetSlotCallbacks() = std::move(Callbacks);
	}

	bool DrawStructMember(UObject* Owner, void* StructPtr, const UScriptStruct& Struct, const char* MemberName,
	                      ImFont* CustomFont, const FPropertyMeta* MetaOverride, const char* DisplayLabel)
	{
		const FProperty* Member = Struct.FindPropertyByName(MemberName);
		if (!Member)
		{
			ImGui::TextDisabled("(Missing %s)", MemberName);
			return false;
		}

		const bool bReadOnly = Member->HasAnyFlags(CPF_EditConst);
		if (bReadOnly)
			ImGui::BeginDisabled();
		const FPropertyMeta* EffectiveMeta = (MetaOverride && MetaOverride->IsSet()) ? MetaOverride : nullptr;
		const bool bChanged = DrawPropertyRow(Owner, StructPtr, *Member, CustomFont, EffectiveMeta, DisplayLabel);
		if (bReadOnly)
			ImGui::EndDisabled();
		return bChanged;
	}

	bool DrawProperty(UObject* Object, const FProperty& Property, ImFont* CustomFont)
	{
		return DetailsPrivate::DrawProperty(Object, Property, CustomFont);
	}

	bool DrawObjectProperties(UObject* Object, ImFont* CustomFont)
	{
		return DrawProperties(Object, CustomFont);
	}

	bool DrawVector3(const char* Label, float* Values, float ResetValue)
	{
		return DrawVector3Controller(Label, Values, ResetValue, 55.0f);
	}

	bool DrawRotator(const char* Label, FRotator& Rotator)
	{
		return DrawRotatorAsXYZ(Label, Rotator);
	}

	bool DrawCollisionSettings(UObject* Owner, FBodyInstance& Body, bool bReadOnly, ImFont* CustomFont)
	{
		const UScriptStruct& Struct = *FBodyInstance::StaticStruct();
		bool bChanged = false;
		ImGui::PushID("CollisionSettings");
		ImGui::BeginDisabled(bReadOnly);

		// ---- Collision Presets ----
		const bool bCustom = Body.IsCustomCollisionProfile();
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		DrawPropertyGridLabel("Collision Presets");
		ImGui::TableSetColumnIndex(1);
		ImGui::SetNextItemWidth(-FLT_MIN);
		const FString Current = bCustom ? FString("Custom...") : Body.CollisionProfileName.ToString();
		if (ImGui::BeginCombo("##CollisionPreset", Current.c_str(), ImGuiComboFlags_HeightLarge))
		{
			if (ImGui::Selectable("Custom...", bCustom))
			{
				Body.SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName());
				bChanged = true;
			}
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("현재 값을 그대로 두고 직접 편집한다");
			ImGui::Separator();
			for (const FCollisionResponseTemplate& Template : UCollisionProfile::GetProfiles())
			{
				const FString Name = Template.Name.ToString();
				if (ImGui::Selectable(Name.c_str(), !bCustom && Body.CollisionProfileName == Template.Name))
				{
					Body.SetCollisionProfileName(Template.Name);
					bChanged = true;
				}
				if (ImGui::IsItemHovered() && !Template.HelpMessage.empty())
					ImGui::SetTooltip("%s", Template.HelpMessage.c_str());
			}
			ImGui::EndCombo();
		}

		// ---- 프리셋이 정하는 값: Custom일 때만 편집한다 (UE와 같다) ----
		ImGui::BeginDisabled(!bCustom);
		bChanged |= FPropertyEditor::DrawStructMember(Owner, &Body, Struct, "CollisionEnabled", CustomFont);
		bChanged |= FPropertyEditor::DrawStructMember(Owner, &Body, Struct, "ObjectType", CustomFont);
		ImGui::EndDisabled();

		// ---- Collision Responses: 접힌 표 ----
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		if (GStructIndentLevel > 0)
		{
			ImGui::SetCursorPosX(ImGui::GetCursorPosX() + static_cast<float>(GStructIndentLevel) * EditorStyle::Scale(12.0f));
		}
		ImGui::AlignTextToFramePadding();
		const bool bOpen = ImGui::TreeNodeEx("Collision Responses", ImGuiTreeNodeFlags_SpanAvailWidth);
		ImGui::TableSetColumnIndex(1);
		const float StartX = ImGui::GetCursorPosX();
		const float Column = std::max(1.0f, ImGui::GetContentRegionAvail().x / 3.0f);
		const char* Headers[] = {"Ignore", "Overlap", "Block"};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			if (Index > 0)
				ImGui::SameLine();
			ImGui::SetCursorPosX(StartX + Column * Index + (Column - ImGui::CalcTextSize(Headers[Index]).x) * 0.5f);
			ImGui::AlignTextToFramePadding();
			ImGui::TextDisabled("%s", Headers[Index]);
		}
		if (bOpen)
		{
			ImGui::BeginDisabled(!bCustom);
			const float Radio = ImGui::GetFrameHeight();
			auto DrawRadios = [&](ECollisionResponse CurrentResponse, bool bMixed) -> int32
			{
				int32 Picked = -1;
				for (int32 Index = 0; Index < 3; ++Index)
				{
					if (Index > 0)
						ImGui::SameLine();
					ImGui::SetCursorPosX(StartX + Column * Index + (Column - Radio) * 0.5f);
					ImGui::PushID(Index);
					if (ImGui::RadioButton("##Response", !bMixed && static_cast<int32>(CurrentResponse) == Index))
						Picked = Index;
					ImGui::PopID();
				}
				return Picked;
			};
			// 첫 줄: 전체 채널을 한 번에
			bool bMixed = false;
			const ECollisionResponse First = Body.CollisionResponses.GetResponse(static_cast<ECollisionChannel>(0));
			for (int32 Channel = 1; Channel < static_cast<int32>(ECC_MAX); ++Channel)
				bMixed |= Body.CollisionResponses.GetResponse(static_cast<ECollisionChannel>(Channel)) != First;
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			DrawPropertyGridLabel("    (모든 채널)");
			ImGui::TableSetColumnIndex(1);
			ImGui::PushID("All");
			if (const int32 Picked = DrawRadios(First, bMixed); Picked >= 0)
			{
				Body.SetResponseToAllChannels(static_cast<ECollisionResponse>(Picked));
				bChanged = true;
			}
			ImGui::PopID();
			for (int32 Channel = 0; Channel < static_cast<int32>(ECC_MAX); ++Channel)
			{
				const ECollisionChannel Typed = static_cast<ECollisionChannel>(Channel);
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				DrawPropertyGridLabel((FString("    ") + UCollisionProfile::GetChannelDisplayName(Typed)).c_str());
				ImGui::TableSetColumnIndex(1);
				ImGui::PushID(Channel);
				if (const int32 Picked = DrawRadios(Body.CollisionResponses.GetResponse(Typed), false); Picked >= 0)
				{
					Body.SetResponseToChannel(Typed, static_cast<ECollisionResponse>(Picked));
					bChanged = true;
				}
				ImGui::PopID();
			}
			ImGui::EndDisabled();
			ImGui::TreePop();
		}
		ImGui::EndDisabled();
		ImGui::PopID();
		return bChanged;
	}
}
