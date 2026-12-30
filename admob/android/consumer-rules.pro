# Google Mobile Ads schedules work through WorkManager, whose database Room makes by its constructor without parameters. The rule of the Room that the ads bring keeps the class and not that constructor, which R8 then removes, and the app ends as it starts.
-keep class * extends androidx.room.RoomDatabase { void <init>(); }
