__thread unsigned long long tlv_first = 0x1122334455667788ull;
__thread unsigned long long tlv_second;
__thread char tlv_text[8];

int main(void)
{
    tlv_first += 1;
    tlv_second = tlv_first;
    tlv_text[0] = (char)tlv_second;
    tlv_text[7] = (char)(tlv_first >> 56);
    return tlv_first == 0x1122334455667789ull ? 0 : 1;
}