#include "Player/CursorAim.h"

FVector CursorAim::PointFromRay(const FVector& Origin, const FVector& Direction, const FArenaTuning& Arena)
{
	const FVector Min(-Arena.HalfLength, -Arena.HalfWidth, 0.0);
	const FVector Max(Arena.HalfLength, Arena.HalfWidth, Arena.Height);

	// The camera is outside looking in, so the surface being pointed at is where the ray leaves the cage.
	double Exit = TNumericLimits<double>::Max();
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		if (FMath::Abs(Direction[Axis]) > UE_KINDA_SMALL_NUMBER)
		{
			const double Plane = Direction[Axis] > 0.0 ? Max[Axis] : Min[Axis];
			Exit = FMath::Min(Exit, (Plane - Origin[Axis]) / Direction[Axis]);
		}
	}

	// A ray that misses the cage altogether is pulled onto its nearest edge.
	const FVector Point = Origin + Direction * FMath::Max(0.0, Exit == TNumericLimits<double>::Max() ? 0.0 : Exit);
	return Point.BoundToBox(Min, Max);
}
