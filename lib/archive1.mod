import lib/std

int second_button = 0;
float x = 400.0;
float y = 400.0;
int crashme = 0;
char[] C = "a";
char[][] Utest = (C, C);
char[] Itext = "Input";
int minI = -1;
int targetBodyID = -1;
int spinActive = 0;
int *surf = LoadSurface("jimmy.png");

int() SpawnBasicMesh = {
    Vertex[4] verts;
    for (int i = 0; i < 4; i = i + 1) {
        verts[i].surface = surf;
        verts[i].UV = (0.0, 0.0);
        verts[i].velocity = (0.0, 0.0, 0.0);
        verts[i].mass = 1.0;
        verts[i].friction = 0.5;
        verts[i].restitution = 0.2;
        verts[i].flammability = 1.0;
    };
    verts[0].position = (-0.5, 2.0, -0.5);
    verts[0].UV = (0.0, 0.0);
    verts[1].position = (0.5, 2.0, -0.5);
    verts[1].UV = (1.0, 0.0);
    verts[2].position = (0.5, 2.0, 0.5);
    verts[2].UV = (1.0, 1.0);
    verts[3].position = (-0.5, 2.0, 0.5);
    verts[3].UV = (0.0, 1.0);

    DistanceConstraint[6] cons;
    int[2][6] pairs = ((0, 1), (1, 2), (2, 3), (3, 0), (0, 2), (1, 3));
    for (int i = 0; i < 6; i = i + 1) {
        int a = pairs[i][0];
        int b = pairs[i][1];
        cons[i].indexA = a;
        cons[i].indexB = b;
        float dx = verts[b].position[0] - verts[a].position[0];
        float dy = verts[b].position[1] - verts[a].position[1];
        float dz = verts[b].position[2] - verts[a].position[2];
        cons[i].restLength = sqrt(dx * dx + dy * dy + dz * dz);
        cons[i].stiffness = 50.0;
        cons[i].damping = 0.2;
    };

    int[3][2] tris = ((0, 1, 2), (0, 2, 3));
    return AddMesh(verts, cons, tris);
};

void() ApplyBodyTextureAndInput = {
    int[] bodies = GetBodyArray();
    if (size(bodies) <= 0) {
        return;
    };

    int id = bodies[0];
    if (targetBodyID >= 0) {
        int found = 0;
        for (int i = 0; i < size(bodies); i = i + 1) {
            if (bodies[i] == targetBodyID) {
                found = 1;
            };
        };
        if (found == 1) {
            id = targetBodyID;
        };
    };

    Body b = ReadPlayerBody(id);
    b.sprite = surf;
    b.suppliedInputs.motion = (1.0, 0.0);
    b.suppliedInputs.jump = 1;
    WritePlayerBody(id, b);
    targetBodyID = id;
    spinActive = 1;
};
char[] vx;
char[] vy;
char[] vz;
float t = 0;
int BACKSHOTBODY = 312321;
void() update = {
    t = t + 0.016;
    if (second_button == 0) {
        if (GenericButton("Click me label", (x), (y), 100, 100)) {
            second_button = second_button + 1;
        };
    };
    #print(itoa(GetRopeCount()) && "\n");
    GenericInputText(&Itext, 200, 200, 100, 100);

    
    GenericInputText(&vx, 200, 500, 100, 25);
    GenericInputText(&vy, 200, 525, 100, 25);
    GenericInputText(&vz, 200, 550, 100, 25);
    if (GenericButton("Jolt", 50, 200, 100, 40)) {
        int i = GetSelectedMesh();
        if (i >= 0) {
            int z = GetVertexCount(i);
            for (int k = 0; k < z; k = k + 1) {
                Vertex v = ReadVertex(i, k);
                v.velocity = v.velocity + (float[3])(atof(vx), atof(vy), atof(vz));
                WriteVertex(i, k, v);
            };
        };

    };
    if (second_button == 1) {
        int[4] scpy = style_background;
        style_background = (100, 100, 100, 255);
        PushPopup(100, 100, 100, 100);
        style_background = scpy;
        GenericLabel(C, 50, 50, 24);
        if (GenericButton(Itext && itoa(size(Utest)), 50, 100, 100, 40)) {
            second_button = second_button + 1;
        };
        PopPopup();
    };
    if (MeshExists(minI)) {
        GenericLabel(itoa(GetVertexCount(minI)), 50, 200, 24);
    };
    if (GenericButton("Turn Mesh Into Bomb", 200, 100, 100, 40)) {
        int i = GetSelectedMesh();
        if (i >= 0) {
            if ((ReadMeshFlag(i)) != BOMB + EQUIPABLE) {
                WriteMeshFlag(i, BOMB + EQUIPABLE);
                WriteMeshTime(i, 0.5);
                WriteMeshPower(i, 100);
                minI = i;
            };
        };
    };

    if (GenericButton("WeirdMeshStuff", 300, 100, 100, 40)) {
        int i = GetSelectedMesh();
        if (i >= 0) {
            int z = GetVertexCount(i);

            for (int k = 0; k < z; k = k + 1) {
                Vertex v = ReadVertex(i, k);
                v.surface = surf;
                v.restitution = 103122130;
                WriteVertex(i, k, v);
            };
        };
        Reset(i);
    };

    if (GenericButton("Spawn Mesh", 400, 100, 100, 40)) {
        int i = SpawnBasicMesh();
    };
    if (GenericButton("?", 400, 140, 100, 40)) {
        int i = GetSelectedBody();
        Body b = ReadPlayerBody(i);
        b.suppliedInputs.unit = BACKSHOTBODY;
        WritePlayerBody(i, b);
        
    };
    int[] k = GetBodyArray();
    for (int i = 0; i < size(k); i = i + 1) {
        
            Body b = ReadPlayerBody(k[i]);
            if (b.suppliedInputs.unit == BACKSHOTBODY) {
                b.suppliedInputs.jump = 0;
                b.suppliedInputs.motion[0] = 0;
                b.suppliedInputs.motion[1] = sin(t*10);
                
                WritePlayerBody(k[i], b);
            };
    };


    if (GenericButton("Texture & Input Body", 500, 100, 120, 40)) {
        ApplyBodyTextureAndInput();
    };

    if (spinActive == 1) {
        if (targetBodyID >= 0) {
            int[] bodies = GetBodyArray();
            int exists = 0;
            for (int i = 0; i < size(bodies); i = i + 1) {
                if (bodies[i] == targetBodyID) {
                    exists = 1;
                };
            };
            if (exists == 1) {
                Body b = ReadPlayerBody(targetBodyID);
                b.sprite = surf;
                b.suppliedInputs.motion = (0.0, 0.0);
                b.suppliedInputs.rotation_move = (121, 1, 1);
                b.rotation = b.suppliedInputs.rotation_move;
                b.suppliedInputs.jump = 0;
                WritePlayerBody(targetBodyID, b);

            } else {
                spinActive = 0;
                targetBodyID = -1;
            };
        };
    };

    if (GenericButton("Delete Everything", 600, 100, 100, 40)) {
        int[] Arr = GetMeshArray();
        for (int i = 0; i < size(Arr); i = i + 1) {
            Delete(Arr[i]);
        };
    };
    if (GenericButton("Genecide", 600, 150, 100, 40)) {
        int[] Arr = GetBodyArray();
        for (int i = 0; i < size(Arr); i = i + 1) {
            Kill(Arr[i]);
        };
    };

};