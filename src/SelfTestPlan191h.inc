    // Round 191h (audit 0.1.35 L-selftest 17b2a0: --selftest took 11 to 14 min of wall time on CI and runs twice in the
    // App ubuntu job): what runSelfTest's blocks (selfTestBlock / selfTestCall, round 190xd) know about the run.
    //
    // - LYNX_SELFTEST_TIMES=<file>: one line per block or wrapped check (LYNX_SELFTEST_CHECK), "<index>\t<source line>\t<ms in
    //   it>\t<ms before it>\t<name>": the code between two of them is timed as the gap before the next one, so the file
    //   accounts for the whole run and shows the heavy checks.
    // - LYNX_SELFTEST_RESOURCES=<file> (round 193b): after each of them "<index>\t<name>\t" and ui/GpuProbe.h's resource
    //   line (live Direct2D images, the GPU's memory in use, private bytes, GDI / USER objects, handles): what grows over a run.
    // - `--selftest <report> <demo> --selftest-group k/N` (0 <= k < N <= 8): the checks called as LYNX_SELFTEST_CHECK
    //   (`const auto fooResult = LYNX_SELFTEST_CHECK (fooCheck (fooLog));`, 168 of them, 921 of a run's 1017 s) are dealt
    //   out between the N groups, and a group leaves out the others' checks: their juce::String result reads "OK", so a
    //   report says OK for what this group did not check and a check is only proven by the report of the group that ran
    //   it. Everything else runs in every group: the blocks (selfTestBlock / selfTestCall: their results start as "ERROR"
    //   or "NO_FL" and are set by the block, 37 s in all), checks with another result type and the code between them.
    //   The report's first line says which group ran ("selftest_group=k/N ran=R of T"); CI runs every group at once and
    //   passes only when each group's report says result=OK. A check's group is its count modulo N, except the checks the
    //   plan names (`--selftest-plan <file>`, tests/selftest-plan.txt from scripts/selftest-plan.py: the heaviest by the
    //   function they call, so moved code keeps its place), which are dealt out one per group in turn. Without
    //   --selftest-group everything runs, as before.
    struct SelfTestPlan
    {
        int group = 0, groups = 1;
        int next = 0, ran = 0, nextCheck = 0; // (nextCheck counts the checks that may be left out)
        juce::File times, resources;
        juce::String nextName; // (the running block's or check's key, for the timing file)
        double lastEnd = 0.0;
        std::vector<juce::String> heavyNames; // (the heaviest, in the order they are dealt out)
        int layoutAtStart = 0; // (round 193d: the shown layout when the running block or check started, and who left another one)
        juce::StringArray leftLayout;
        // a check's key: the function it calls ("lynx::fooSelfTest", "issue258Check"), or a named block's name
        static juce::String keyOf (const char* name)
        {
            return juce::String (name).upToFirstOccurrenceOf ("(", false, false).trim();
        }
        bool picks (int index, const char* name) const
        {
            if (groups <= 1)
                return true;
            if (name != nullptr)
                if (const auto h = std::find (heavyNames.begin(), heavyNames.end(), keyOf (name)); h != heavyNames.end())
                    return (int) (h - heavyNames.begin()) % groups == group;
            return index % groups == group;
        }
    };
    static SelfTestPlan& selfTestPlan()
    {
        static SelfTestPlan plan;
        return plan;
    }
    // reads `--selftest-group k/N` and LYNX_SELFTEST_TIMES (runSelfTest calls it first)
    static void selfTestPlanStart (const juce::StringArray& args)
    {
        auto& plan = selfTestPlan();
        plan = {};
        if (const auto g = args.indexOf ("--selftest-group"); g >= 0 && g + 1 < args.size())
        {
            const auto spec = args[g + 1].unquoted();
            const auto k = spec.upToFirstOccurrenceOf ("/", false, false).getIntValue();
            const auto n = spec.fromFirstOccurrenceOf ("/", false, false).getIntValue();
            if (spec.containsChar ('/') && n >= 1 && n <= 8 && k >= 0 && k < n)
                plan.group = k, plan.groups = n;
        }
        // `--selftest-plan <file>` (tests/selftest-plan.txt on CI): the heaviest of a full run (LYNX_SELFTEST_TIMES's names),
        // one per line, heaviest first ('#' starts a comment); a name no longer called only drops out of the plan
        if (const auto f = args.indexOf ("--selftest-plan"); f >= 0 && f + 1 < args.size())
        {
            juce::StringArray lines;
            lines.addLines (juce::File::getCurrentWorkingDirectory().getChildFile (args[f + 1].unquoted()).loadFileAsString());
            for (auto line : lines)
                if (line = line.upToFirstOccurrenceOf ("#", false, false).trim(); line.isNotEmpty())
                    plan.heavyNames.push_back (line);
        }
        if (const auto f = juce::SystemStats::getEnvironmentVariable ("LYNX_SELFTEST_TIMES", {}); f.isNotEmpty())
        {
            plan.times = juce::File (f);
            plan.times.replaceWithText ("index\tline\tms\tbefore_ms\tname\n", false, false, "\n");
        }
        if (const auto f = juce::SystemStats::getEnvironmentVariable ("LYNX_SELFTEST_RESOURCES", {}); f.isNotEmpty())
        {
            plan.resources = juce::File (f);
            plan.resources.replaceWithText ("index\tname\tresources\n" + juce::String ("-1\tstart\t") + lynx::gpuprobe::resourceLine() + "\n", false, false, "\n");
        }
        plan.lastEnd = juce::Time::getMillisecondCounterHiRes();
    }
    // a block or check starts: whether it runs (only a check that may be left out, `skippable`, is dealt to a group)
    static bool selfTestBlockBegins (int line, const char* name, bool skippable)
    {
        auto& plan = selfTestPlan();
        juce::ignoreUnused (line);
        plan.nextName = name != nullptr ? SelfTestPlan::keyOf (name) : juce::String();
        plan.layoutAtStart = (int) lynx::layoutstyle::current();
        return ! skippable || plan.picks (plan.nextCheck++, name);
    }
    static void selfTestBlockEnds (int line, double started, bool ran)
    {
        auto& plan = selfTestPlan();
        const auto now = juce::Time::getMillisecondCounterHiRes();
        if (plan.times != juce::File())
            plan.times.appendText (juce::String (plan.next) + "\t" + juce::String (line) + "\t" + juce::String (ran ? now - started : 0.0, 1) + "\t"
                                   + juce::String (started - plan.lastEnd, 1) + "\t" + plan.nextName + (ran ? "" : "\tskipped") + "\n", false, false, "\n");
        if (plan.resources != juce::File())
            plan.resources.appendText (juce::String (plan.next) + "\t" + plan.nextName + "\t" + lynx::gpuprobe::resourceLine() + "\n", false, false, "\n");
        if (const auto layout = lynx::layoutstyle::current(); (int) layout != plan.layoutAtStart)
            plan.leftLayout.add ((plan.nextName.isNotEmpty() ? plan.nextName : juce::String ("line ") + juce::String (line)) + " " + lynx::layoutstyle::id (layout));
        plan.layoutAtStart = (int) lynx::layoutstyle::current(); // (selfTestCall has no begin of its own)
        plan.nextName = {};
        plan.ran += ran ? 1 : 0;
        ++plan.next;
        plan.lastEnd = now;
    }
    // the report's first lines: who left another layout shown (if any), and the group under --selftest-group
    static juce::String selfTestPlanLine()
    {
        const auto& plan = selfTestPlan();
        // (round 193d: not a fault by itself, but the next check starts in that layout, and another group's checks follow another one)
        const auto left = plan.leftLayout.isEmpty() ? juce::String() : "selftest_layout_left_by=" + plan.leftLayout.joinIntoString (", ") + "\n";
        if (plan.groups <= 1)
            return left;
        return left + "selftest_group=" + juce::String (plan.group) + "/" + juce::String (plan.groups) + " ran=" + juce::String (plan.ran)
               + " of " + juce::String (plan.next) + " (blocks and checks; the other groups' checks were not run here: their results read OK)\n";
    }
    // A check that needs FL's Pattern layout with the Playlist's automation lanes off (as a fresh profile starts) sets them
    // for its run and puts back what it found: under --selftest-group the checks that ran before it in a whole run, and
    // left these app-wide settings as they found them by chance, may be another group's (round 191h)
    struct SelfTestPatternLayout
    {
        lynx::layoutstyle::Style style = lynx::layoutstyle::current();
        bool lanes = lynx::autolanes::shown();
        SelfTestPatternLayout()
        {
            lynx::layoutstyle::setCurrent (lynx::layoutstyle::Style::pattern);
            lynx::autolanes::setShown (false);
        }
        ~SelfTestPatternLayout()
        {
            lynx::layoutstyle::setCurrent (style);
            lynx::autolanes::setShown (lanes);
        }
    };
