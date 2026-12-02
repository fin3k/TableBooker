#ifndef SUPABASE_API_H
#define SUPABASE_API_H

#define OCCUPIED_TIME_MINUTES 20UL

bool sendTableStatus(const char* status, unsigned int remainingSeconds = 0);

#endif // SUPABASE_API_H