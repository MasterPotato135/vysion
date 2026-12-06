public class Main
{
    public static async int work()
    {
        return 7;
    }

    public static async int negative_work()
    {
        return -7;
    }

    public static promise<int> forward_work()
    {
        return work();
    }

    public static async int chained_work()
    {
        int value = await work();
        return value + 1;
    }

    public static async void finish()
    {
        return;
    }

    public static void main()
    {
        promise<int> result_promise = forward_work();
        int result = await result_promise;
        int repeated_result = await result_promise;
        int negative_result = await negative_work();
        int chained_result = await chained_work();

        if (result == 7 && repeated_result == 7 && negative_result == -7 && chained_result == 8)
        {
            system.output(0, "PASS", 4);
        }
        else
        {
            system.output(0, "FAIL", 4);
        }

        promise<void> completion = finish();
        await completion;
    }
}
