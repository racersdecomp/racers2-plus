/* CORE-MATH calls roundeven (C23), which mingw-w64's CRT does not have. The game runs in round-to-nearest, where rint is it. */
double roundeven(double x)
{
	return __builtin_rint(x);
}
