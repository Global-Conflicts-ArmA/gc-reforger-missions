//! Insurgency on Zargabad: a town made of Darksidesix's squares.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class WADE_IZ_Town : WADE_INS_Town
{
	//------------------------------------------------------------------------------------------------
	override protected WADE_INS_Square MakeSquare(string name, vector center, GC_MapShapeComponent shape)
	{
		// The shapes lie at sea level.
		WADE_IZ_Square square = new WADE_IZ_Square(m_Director, this, WADE_INS_Tools.Ground(center), shape);
		WADE_IZ_DirectorComponent.Get().AddSquare(square, name);
		return square;
	}
}
