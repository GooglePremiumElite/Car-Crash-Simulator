import lib/std
int i = 0;
int done = 0;

int KILLER = 38912;
float t = 0;
NewCamera("cloud");
Camera cCam  = ReadCamera("cloud");
cCam.position = (0, 0, 0);
WriteCamera("cloud", cCam);
NewShader("cloud", SHADER_GROUND_STENCIL, (0));
NewShader("cloud", SHADER_GRAIN, (0.3, 100, 100));
NewShader("cloud", SHADER_GROUND_STENCIL, (1));
NewShader("cloud", SHADER_MULTIPLY, (1.3, 1.3, 1.3));
void() update = {
    2;
};
