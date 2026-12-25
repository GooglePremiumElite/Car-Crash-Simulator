import lib/std

char[] nname = "rat.txt";
int _setting_added = 0;

int _file = -1;
char[] _buf = STD_EMPTY_INVALID_INTERNAL_BUFFER;
int _len = 0;
int _pos = 0;
int _eof = 0;
int _chunks = 0;
int _bad = 0;
float[10] _DIGIT = (0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0);

# ---------- fast reading: no strings are built at all ----------

void() _Refill = {
    _pos = 0;
    _chunks = _chunks + 1;
    _buf = Read(_file, 4096);
    _len = size(_buf);
    if (_len < 2) { _eof = 1; };
    if (_chunks > 4096) { _eof = 1; };
    return;
};

# next non-null character, or a space once the file is finished
int() _NextChar = {
    while (_eof == 0) {
        if (_pos < _len) {
            int c = _buf[_pos];
            _pos = _pos + 1;
            if (c > 0) { return c; };
        } else {
            _Refill();
        };
    };
    return 32;
};

# skips whitespace, returns the first real character
int() _FirstChar = {
    int c = _NextChar();
    while (c < 33) {
        if (_eof == 1) { return 32; };
        c = _NextChar();
    };
    return c;
};

void() _SkipWord = {
    int c = _FirstChar();
    while (c > 32) {
        c = _NextChar();
    };
    return;
};

int() _ReadInt = {
    int c = _FirstChar();
    if (c < 33) { _bad = 1; return 0; };
    int val = 0;
    int sign = 1;
    while (c > 32) {
        int other = 1;
        if (c > 47) {
            if (c < 58) {
                val = val * 10 + (c - 48);
                other = 0;
            };
        };
        if (other == 1) {
            if (c == 45) { sign = -1; } else { _bad = 1; };
        };
        c = _NextChar();
    };
    return val * sign;
};

float() _ReadFloat = {
    int c = _FirstChar();
    if (c < 33) { _bad = 1; return 0.0; };
    float val = 0.0;
    float div = 1.0;
    float sign = 1.0;
    int dot = 0;
    int inexp = 0;
    int ex = 0;
    int exneg = 0;
    while (c > 32) {
        int other = 1;
        if (c > 47) {
            if (c < 58) {
                other = 0;
                int d = c - 48;
                if (inexp == 1) {
                    ex = ex * 10 + d;
                } else {
                    val = val * 10.0 + _DIGIT[d];
                    if (dot == 1) { div = div * 10.0; };
                };
            };
        };
        if (other == 1) {
            if (c == 46) { dot = 1; other = 0; };
            if (c == 101) { inexp = 1; other = 0; };
            if (c == 69) { inexp = 1; other = 0; };
            if (c == 43) { other = 0; };
            if (c == 45) {
                other = 0;
                if (inexp == 1) { exneg = 1; } else { sign = 0.0 - 1.0; };
            };
            # anything else (nan, inf, junk) is rejected
            if (other == 1) { _bad = 1; };
        };
        c = _NextChar();
    };
    float out = val / div;
    if (ex > 40) { ex = 40; };
    for (int i = 0; i < ex; i = i + 1) {
        if (exneg == 1) { out = out / 10.0; } else { out = out * 10.0; };
    };
    return out * sign;
};

# ---------- save: one Write per line ----------

char[](char[] line, float val) _Add = {
    char[] out = line && " ";
    return out && ftoa(val);
};

int(int mesh, char[] path) SaveMesh = {
    if (MeshExists(mesh) == 0) { return 0; };
    int f = Open(path, "w");
    if (f < 0) { return 0; };

    char[] head = "MESH " && itoa(ReadMeshFlag(mesh));
    head = _Add(head, ReadMeshTime(mesh));
    head = _Add(head, ReadMeshPower(mesh));
    head = _Add(head, ReadMeshGravity(mesh));
    Write(f, head && "\n");

    int vcount = GetVertexCount(mesh);
    char[] vhead = "VERTICES " && itoa(vcount);
    Write(f, vhead && "\n");
    for (int i = 0; i < vcount; i = i + 1) {
        Vertex v = ReadVertex(mesh, i);
        char[] line = ftoa(v.position[0]);
        line = _Add(line, v.position[1]);
        line = _Add(line, v.position[2]);
        line = _Add(line, v.UV[0]);
        line = _Add(line, v.UV[1]);
        line = _Add(line, v.velocity[0]);
        line = _Add(line, v.velocity[1]);
        line = _Add(line, v.velocity[2]);
        line = _Add(line, v.mass);
        line = _Add(line, v.friction);
        line = _Add(line, v.restitution);
        line = _Add(line, v.flammability);
        Write(f, line && "\n");
    };

    int ccount = GetDistanceConstraintCount(mesh);
    char[] chead = "CONSTRAINTS " && itoa(ccount);
    Write(f, chead && "\n");
    for (int j = 0; j < ccount; j = j + 1) {
        DistanceConstraint dc = ReadDistanceConstraint(mesh, j);
        char[] line = itoa(dc.indexA);
        line = line && " ";
        line = line && itoa(dc.indexB);
        line = _Add(line, dc.restLength);
        line = _Add(line, dc.stiffness);
        line = _Add(line, dc.damping);
        Write(f, line && "\n");
    };

    int tcount = GetTriangleCount(mesh);
    char[] thead = "TRIANGLES " && itoa(tcount);
    Write(f, thead && "\n");
    for (int k = 0; k < tcount; k = k + 1) {
        int[3] tri = ReadTriangle(mesh, k);
        char[] line = itoa(tri[0]);
        line = line && " ";
        line = line && itoa(tri[1]);
        line = line && " ";
        line = line && itoa(tri[2]);
        Write(f, line && "\n");
    };

    Write(f, "END\n");
    Close(f);
    print("[save] done, vertices=" && itoa(vcount));
    return 1;
};

# ---------- load ----------

int(char[] why) _Fail = {
    print("[load] FAIL " && why);
    Close(_file);
    return -1;
};

int(int idx, int vcount) _BadIndex = {
    if (idx < 0) { return 1; };
    if (idx < vcount) { return 0; };
    return 1;
};

int(char[] path) LoadMesh = {
    _file = Open(path, "r");
    if (_file < 0) {
        print("[load] FAIL could not open");
        return -1;
    };
    _len = 0;
    _pos = 0;
    _eof = 0;
    _chunks = 0;
    _bad = 0;

    _SkipWord();
    int flag = _ReadInt();
    float time = _ReadFloat();
    float power = _ReadFloat();
    float gravity = _ReadFloat();

    _SkipWord();
    int vcount = _ReadInt();
    if (vcount < 1) { return _Fail("bad vertex count"); };
    if (vcount > 100000) { return _Fail("vertex count too big"); };
    print("[load] 1 vertices " && itoa(vcount));

    # append in blocks of 64 so the big array is copied far less often
    Vertex[] verts;
    Vertex[] vblock;
    int n = 0;
    for (int i = 0; i < vcount; i = i + 1) {
        Vertex v;
        v.surface = 0;
        v.position[0] = _ReadFloat();
        v.position[1] = _ReadFloat();
        v.position[2] = _ReadFloat();
        v.UV[0] = _ReadFloat();
        v.UV[1] = _ReadFloat();
        v.velocity[0] = _ReadFloat();
        v.velocity[1] = _ReadFloat();
        v.velocity[2] = _ReadFloat();
        v.mass = _ReadFloat();
        v.friction = _ReadFloat();
        v.restitution = _ReadFloat();
        v.flammability = _ReadFloat();
        if (_bad == 1) { return _Fail("bad vertex " && itoa(i)); };
        if (n == 0) { vblock = (Vertex[])v; } else { vblock = vblock && (Vertex[])v; };
        n = n + 1;
        if (n == 64) {
            verts = verts && vblock;
            n = 0;
        };
    };
    if (n > 0) { verts = verts && vblock; };
    if (size(verts) == vcount) { 2;} else { return _Fail("vertex array size " && itoa(size(verts))); };

    _SkipWord();
    int ccount = _ReadInt();
    print("[load] 2 constraints " && itoa(ccount));
    DistanceConstraint[] cons;
    DistanceConstraint[] cblock;
    n = 0;
    for (int j = 0; j < ccount; j = j + 1) {
        DistanceConstraint dc;
        dc.indexA = _ReadInt();
        dc.indexB = _ReadInt();
        dc.restLength = _ReadFloat();
        dc.stiffness = _ReadFloat();
        dc.damping = _ReadFloat();
        if (_bad == 1) { return _Fail("bad constraint " && itoa(j)); };
        if (_BadIndex(dc.indexA, vcount)) { return _Fail("bad index in constraint " && itoa(j)); };
        if (_BadIndex(dc.indexB, vcount)) { return _Fail("bad index in constraint " && itoa(j)); };
        if (n == 0) { cblock = (DistanceConstraint[])dc; } else { cblock = cblock && (DistanceConstraint[])dc; };
        n = n + 1;
        if (n == 64) {
            cons = cons && cblock;
            n = 0;
        };
    };
    if (n > 0) { cons = cons && cblock; };

    _SkipWord();
    int tcount = _ReadInt();
    if (_bad == 1) { return _Fail("bad triangle count"); };
    print("[load] 3 triangles " && itoa(tcount));

    # placeholders first (one number = one triangle), real corners are written after AddMesh
    int[3][] tris;
    int[1] blank;
    blank[0] = 0;
    for (int t = 0; t < tcount; t = t + 1) {
        tris = tris && (int[3][])blank;
    };

    print("[load] 4 calling AddMesh");
    int newMesh = AddMesh(verts, cons, tris);
    if (MeshExists(newMesh) == 0) { return _Fail("AddMesh made nothing"); };
    if (GetTriangleCount(newMesh) == tcount) { 2; } else {
        Delete(newMesh);
        return _Fail("wrong triangle count");
    };

    print("[load] 5 writing triangles");
    for (int k = 0; k < tcount; k = k + 1) {
        int[3] tri;
        tri[0] = _ReadInt();
        tri[1] = _ReadInt();
        tri[2] = _ReadInt();
        for (int e = 0; e < 3; e = e + 1) {
            if (_BadIndex(tri[e], vcount)) { _bad = 1; };
        };
        if (_bad == 1) {
            Delete(newMesh);
            return _Fail("bad triangle " && itoa(k));
        };
        WriteTriangle(newMesh, k, tri);
    };
    Close(_file);

    WriteMeshFlag(newMesh, flag);
    WriteMeshTime(newMesh, time);
    WriteMeshPower(newMesh, power);
    WriteMeshGravity(newMesh, gravity);
    print("[load] 6 DONE mesh=" && itoa(newMesh));
    return newMesh;
};

void() update = {
    if (_setting_added == 0) {
        AddSetting("Save", "rat.txt", &nname);
        _setting_added = 1;
    };
    if (GenericButton("Save Mesh", 160, 60, 100, 30)) {
        int mesh = GetSelectedMesh();
        if (MeshExists(mesh)) {
            if (SaveMesh(mesh, nname) == 0) { print("[save] FAIL could not open"); };
        } else {
            print("[save] select a mesh first");
        };
    };
    if (GenericButton("Load Mesh", 270, 60, 100, 30)) {
        LoadMesh(nname);
    };
};