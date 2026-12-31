int outer(int x)
{
    int nested(int y) { return x + y; }
    return nested(2);
}
