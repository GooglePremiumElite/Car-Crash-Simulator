import lib/std
int i = 0;
int done = 0;

int KILLER = 38912;
float t = 0;
void() update = {
    t = t+ 0.5;
    if (GenericButton("Kill!", 100, 100, 100, 40)) {
        int body = GetSelectedBody();
        if (body != -1) {
            Body bod = ReadPlayerBody(body);
            bod.suppliedInputs.unit = KILLER;
            WritePlayerBody(body, bod);
        }
    };
    int[] bodies = GetBodyArray();
    for (int i = 0; i < size(bodies); i = i + 1) {
        Body bod = ReadPlayerBody(bodies[i]);
        bod.suppliedInputs.click = sin(t) > 0.9;
        bod.suppliedInputs.lclick = sin(100 * t) > 0;
        if (bod.suppliedInputs.unit == KILLER) {
            int[] mesharray = GetMeshArray();
            int found = 0;
                for (int u = 0; u < size(mesharray); u = u + 1) {
                    int Flags = ReadMeshFlag(mesharray[u]);
                    
                    if (((Flags / GUN - 1)/2 * 2 == (Flags / GUN - 1)) | ((Flags / FLAMETHROWER - 1)/2 * 2 == (Flags / FLAMETHROWER - 1))) {
                        float[3] position = ReadVertex(mesharray[u], rand()*20).position;
                        float[3] dir = position - bod.minP;
                        bod.rotation[1] = atan2(dir[2], -dir[0]) * 180 / 3.14159-90;
                            bod.suppliedInputs.motion = (0, 1);
                        bod.suppliedInputs.equip = 1;
                        
                    };
                };
            int[] v = ExtractOwnedMeshes(bodies[i]);
            if (size(v) > 0) {
                int Flags = ReadMeshFlag(v[0]);
                if ((Flags / GUN - 1)/2 * 2 == (Flags / GUN - 1)) found = 1;
                if ((Flags / FLAMETHROWER - 1)/2 * 2 == (Flags / FLAMETHROWER - 1)) found = 2;
            };
            ReturnOwnedMesh(bodies[i], v);
            if (found == 1) {
                for (int k = 0; k < size(bodies); k = k + 1) {
                    if (k != i) {
                        Body bod2 = ReadPlayerBody(bodies[k]);
                        float[3] position = (bod2.minP + bod2.maxP)/2;
                        float[3] dir = position - (bod.maxP + bod2.minP)/2;
                        bod.rotation[1] = atan2(dir[2], -dir[0]) * 180 / 3.14159-90 + rand()*3.0;
                        if (dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2] > 50) 
                            bod.suppliedInputs.motion = (0, 1)
                        else bod.suppliedInputs.motion = (0, 0);
                    }
                }
            };
            if (found == 2) {
                for (int k = 0; k < size(bodies); k = k + 1) {
                    if (k != i) {
                        Body bod2 = ReadPlayerBody(bodies[k]);
                        float[3] position = (bod2.minP + bod2.maxP)/2;
                        float[3] dir = position - (bod.maxP + bod2.minP)/2;
                        bod.rotation[1] = atan2(dir[2], -dir[0]) * 180 / 3.14159-90 + rand()*3.0;
                        bod.suppliedInputs.motion = (0, 1)
                    }
                }
            }
        };
        WritePlayerBody(bodies[i], bod);
        
    }
};
