public class Main
{
    public static async int work()
    {
        return 7;
    }

    public static async int await_value(promise<int> value)
    {
        return await value;
    }

    public static yield int values()
    {
        yield 1;
        yield 2;
        yield 3;
    }

    public static promise<int> forward(promise<int> value)
    {
        return value;
    }

    public static void discard()
    {
        promise<int> dropped = work();
        return;
    }

    public static void main()
    {
        discard();
        while (true)
        {
            promise<int> broken = work();
            break;
        }
        boolean once = true;
        while (once)
        {
            promise<int> continued = work();
            once = false;
            continue;
        }
        promise<int> first = work();
        {
            promise<int> scoped = first;
        }
        promise<int> second = forward(first);
        promise<int> async_forwarded = await_value(first);
        promise<int> replaced;
        replaced = work();
        replaced = first;
        int first_result = await first;
        int second_result = await second;
        int async_result = await async_forwarded;
        int replacement_result = await replaced;
        yield int item = values();
        int total = 0;
        when yield.update()
        {
            total += yield.back();
        }
        promise<char[]> input = system.console_input();
        char[] line = await input;

        if (first_result == 7 && second_result == 7 && async_result == 7 && replacement_result == 7 &&
            total == 6)
        {
            system.output(0, "PASS", 4);
        }
        else
        {
            system.output(0, "FAIL", 4);
        }
    }
}
