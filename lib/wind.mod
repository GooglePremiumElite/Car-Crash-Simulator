import lib/std

int() SpawnBasicMesh = {
    Vertex[4] verts;
    for (int i = 0; i < 4; i = i + 1) {
        
        verts[i].surface = (int*)0;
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
        cons[i].stiffness = 1.0;
        cons[i].damping = 0.2;
    };

    int[3][2] tris = ((0, 1, 2), (0, 2, 3));
    return AddMesh(verts, cons, tris);
};
char[] uw = " ";

char[] windX = "0.0";
char[] windY = "0.0";
char[] windZ = "0.0";

char[] m = " ";
void() update = {
    
    AddSetting("|", " ", &uw);
    AddSetting("windX", "0.0", &windX);
    AddSetting("windY", "0.0", &windY);
    AddSetting("windZ", "0.0", &windZ);
    float wx = atof(windX);
    float wy = atof(windY);
    float wz = atof(windZ);
    int[] mesharr = GetMeshArray();
    for (int i = 0; i < size(mesharr); i = i + 1) {
        int z = GetVertexCount(mesharr[i]);
        for (int k = 0; k < z; k = k + 1) {
            Vertex v = ReadVertex(mesharr[i], k);
            char[] s = itoa(SurfaceDimensions(v.surface)[0]);
            if (v.mass > 0) {
                v.velocity = v.velocity + (wx, wy, wz) / v.mass * dt;
            };
            WriteVertex(mesharr[i], k, v)
        };
    };
    int[] bodyarr = GetBodyArray();
    for (int i = 0; i < size(bodyarr); i = i + 1) {
        Body b = ReadPlayerBody(bodyarr[i]);
        b.velocity = b.velocity + (wx, wy, wz) / b.buffness * dt;
        WritePlayerBody(bodyarr[i], b);
    };
};