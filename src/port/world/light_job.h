struct lamp_job
{
	float m[3][4], light[4], eye[4];		/* world to x, y, w of the picture; eye: seen from the light */
	float radius, away, lens, faint; int specular, slices;
	int fade;		/* its fading picture is known: light_fade.h */
};
