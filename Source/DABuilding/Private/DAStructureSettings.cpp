// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAStructureSettings.h"

UDAStructureSettings::UDAStructureSettings()
{
	const auto Paint = [this](EDAShapeLook Look, const FLinearColor& Color)
	{
		FDAShapePaint& Entry = Paints.AddDefaulted_GetRef();
		Entry.Look = Look;
		Entry.Color = Color;
	};
	Paint(EDAShapeLook::Stone, FLinearColor(0.16f, 0.15f, 0.14f));
	Paint(EDAShapeLook::Timber, FLinearColor(0.07f, 0.04f, 0.02f));
	Paint(EDAShapeLook::Plaster, FLinearColor(0.42f, 0.36f, 0.27f));
	Paint(EDAShapeLook::Thatch, FLinearColor(0.24f, 0.17f, 0.07f));
}
