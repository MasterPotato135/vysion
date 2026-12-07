public class Main
{
    public static async int add(int amount, mut atomic<int> counter)
    {
        int previous = counter.fetch_add(amount);
        return previous;
    }

    public static async int subtract(int amount, mut atomic<int> counter)
    {
        int previous = counter.fetch_sub(amount);
        return previous;
    }

    public static void main()
    {
        atomic<int> direct_counter = 0;
        int direct_previous = direct_counter.fetch_add(7);
        int direct_value = direct_counter.load();
        direct_counter.store(4);
        int stored_value = direct_counter.load();

        atomic<int> counter = 0;
        let (old_value, added_value) = await add(7, counter);
        promise<int> pending = subtract(2, counter);
        let (old_after_add, final_value) = await pending;
        int loaded_value = counter.load();

        if (direct_previous == 0 && direct_value == 7 && stored_value == 4 &&
            old_value == 0 && added_value == 7 &&
            old_after_add == 7 && final_value == 5 && loaded_value == 5)
        {
            system.output(0, "PASS", 4);
        }
        else
        {
            system.output(0, "FAIL", 4);
        }
    }
}
